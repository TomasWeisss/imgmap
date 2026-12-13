# Formats

ImgMap caches data into three files - item metadata, computed embeddings, and map layout. Items are indexed globally, so the data for item N is at index N in all files.

Files share a single 64 byte header, differing only in the last 2 bytes of the magic string `"IMGMAPXX"`, followed by an array of records and a string table.

| Field         | Size         | Type     |
|---------------|--------------|----------|
| Magic         | 8B           | `u64`    |
| Version       | 8B           | `u64`    |
| Header Size   | 8B           | `u64`    |
| Generation ID | 16B          | `u8[16]` |
| Record Count  | 8B           | `u64`    |
| Record Size   | 8B           | `u64`    |
| Strings Size  | 8B           | `u64`    |
| Records       | Count * Size | `byte[]` |
| Strings       | Strings Size | `byte[]` |

Notes:

- All fields are stored as little-endian.
- Version fields denote the version of the file type they're in.
- Strings are saved according to [ELF String Table](https://refspecs.linuxbase.org/elf/gabi4+/ch4.strtab.html) - null-terminated, first byte is null, offsets relative to start of
  string section.

## Items

Contains a metadata list of all discovered image files used to pair images with their filesystem paths and detect modification, moving, and deleting.

Each time it's (re)generated, it receives a new GUID. Interim edits like adding a file, updating a file's location, or deleting a file do not cause regeneration - that's done in
bulk periodically. Both the Embeddings and Layout files contain a GUID of the Items file they were generated from and if it no longer matches, they are also regenerated.

The file is identified by magic string `"IMGMAPIM"` and one record is:

| Field              | Size | Type  |
|--------------------|------|-------|
| Path String Offset | 8B   | `u64` |
| Last Modified      | 8B   | `i64` |
| Size               | 8B   | `u64` |
| Width              | 4B   | `u32` |
| Height             | 4B   | `u32` |

Notes:

- A path string offset of 0 is used as a tombstone for deleted items.
- Paths are encoded as UTF-8, absolute, and with platform-native separators.
- Last modified is stored as 100ns ticks since 1970-01-01 UTC excluding leap seconds.

## Embeddings

Saves computed embeddings for each image.

The file is identified by magic string `"IMGMAPEM"` and one record is:

| Field  | Size     | Type        |
|--------|----------|-------------|
| Values | 768 * 2B | `fp16[768]` |

Notes:

- The version field also reflects changes to the embedding model.

## Layout

Holds map positions of images.

The file is identified by magic string `"IMGMAPML"` and one record is:

| Field        | Size | Type   |
|--------------|------|--------|
| X coordinate | 8B   | `fp64` |
| Y coordinate | 8B   | `fp64` |
