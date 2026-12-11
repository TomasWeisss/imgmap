# ImgMap
Fast simple image viewer with similarity map and native search.

Inspired by File Pilot and F3D.

## Features
- Start instantly.
- Small file size and memory usage.
- Fullscreen image view.
- Hover preview.
- Open multiple images:
  - Single window, next to each other (allow comparing images as wipe slider, diff heatmap, and embedding similarity score).
  - Multiple windows? So that user can position them wherever on the screen, needs to share instance of backend, texture atlas, etc.
- Multiplatform as long term plan but Windows first.
- Intelligent labeling - pick candidate images, have a model describe them (sentence or tags?) and then embed that to assign it to fitting images (no pre-picked static list of labels). Also allow fuzzy searching by embedding a user-entered search term.
- Competent OCR.
- Wide image format support including HDR.
- Hide duplicates below a threshold (or maybe group them under one image in the map).
- Folder navigation.
- Drag/draw to select multiple images.

## Ideas
- Can we reuse thumbnails that already exist from Windows?
- Virtual texturing/atlasing for images? We might not actually need to render that many images at once as the further we zoom out, the fewer images make sense to show.
- Render dots as smooth-union SDF shape when zoomed out a lot. Color it by the underlying images or even show a blurred representative image on the blob so it's easier to orient among groups when skimming.
- Instead of switching images to dots as we zoom in, similar images could smoothly merge into one larger one until we get to the SDF blob. Question is how that transition would work.
- Identify images by path by default, only check hash if image is not of known path.
  - This could avoid having to hash images as most will not change location. And if they do, the hash will still recognize them and update the path.
- Support for HDR images and videos.
- Read all storage for new images like Everything with NTFS USN change journal.
- After the app is closed, keep it running in the background for some time as user is likely to open images in waves.
- Mirage VLM for object and relationship labeling and OCR.

## Questions
- What to do when new images appear while a map already exists?
  - How to detect new images appearing, as they can be anywhere on the file system?
  - How to incrementally and non-disruptively update the layout?
  - If incremental step isn't equivalent to full layout, when to redo it?
- How to show zoomed out clusters?
  - Representative images make it easy to navigate.
  - Dots/blobs/heatmap indicate how many images and how well grouped there are.
- Can we avoid brute force for similarity search? Like creating a latent space -> 2D space mapping.
