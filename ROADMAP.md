# ImgMap roadmap

A step-by-step path from an empty folder to the app described in `README.md`. Each phase ends in something
you can run, and lists what you'll learn, the steps, a "done when" check, common pitfalls and reading.

**How to use it:**
- Work top to bottom. Phases 0–6 are the **MVP**: a fast image viewer that zooms out into a map. From phase 7
  on the app stops depending on the Python prototype. Phases 10+ are the fun extras, and their order is up to you.
- Tick off the checkboxes. When you make a real decision, write it in the decision log at the bottom (one or two lines
  with the reason). Future you will thank you.
- Measure, don't guess. Get Tracy in early (phase 1) and check the budgets below at the end of each phase.
- Don't polish a phase forever. "Done when" is the bar; any extra polish goes into later phases.

---

## Budgets (the "instant" in numbers)

Adjust them once you've measured, but keep having numbers.

| What | Budget |
|---|---|
| Cold start → first frame with the image (typical screenshot, ≤ 4K PNG/JPEG) | < 150 ms (stretch goal: < 100 ms) |
| Open while already running (single instance) → image on screen | < 30 ms |
| Next/previous image in a folder, cached neighbours | 1 frame |
| Frame time while zooming around a 100k-image map | < 4 ms GPU, < 2 ms CPU |
| Idle (nothing changing) | ~0% CPU/GPU, no frames rendered |
| Exe size, without the ML runtime | < 5 MB |
| Memory with the viewer open on one image | < 100 MB (most of it the image itself) |

---

## Phase 0 — Groundwork and reference data

**Goal:** a repo, a build, and data from the prototype so the renderer can be built before any C++ ML code exists.

**Learn:** binary file formats (headers, versions, alignment, endianness), memory-mapped files.

**Steps**
- [ ] `git init`, `.gitignore`, `.clang-format`, a CMake + FetchContent build (volk, Vulkan-Headers, GLFW). The tenebrae CMake is a reasonable starting point, but build this one up as you go.
- [ ] Pick a **test corpus**: copy `D:\Data\ScreenshotArchive` (or a subset) somewhere stable. Add a few nasty files too:
      a 16K+ panorama, a CMYK JPEG, a 16-bit PNG, a progressive JPEG, an EXIF-rotated phone photo, a 1×1 image, a broken file.
- [ ] Design the formats **split the way they'll stay**. Python is only a temporary writer; from phase 7 the C++ indexer writes the same files.
      - `items.bin`: per-image metadata (identity, path offset, width, height, size, mtime) plus a string blob for paths.
      - `layout.bin`: positions keyed by item ID. Kept separate because the layout is recomputed independently of the metadata.
      - Each file gets: magic, version, count, fixed-size records. Write the layouts down in `docs/formats.md`.
- [ ] Extend the prototype's `embed.py` (or a small separate Python script reading its outputs) to write both files.
      Also save the CLIP embeddings for 20–50 images together with those images: they're the **reference outputs** for phase 8.
- [ ] Write a tiny C++ reader that memory-maps both files (`CreateFileMapping`/`MapViewOfFile`), checks the headers and prints the first 10 items.
      This reader pattern (mmap, header + version check, records, string blob) is the part you'll reuse for every later file.

**Done when:** the C++ program memory-maps both files and prints correct items with their positions.

**Pitfalls:** struct padding (use fixed-size types and `static_assert(sizeof(...))`); forgetting a version field and
then being stuck with v0 forever. Don't over-design v0 either: the version field exists so you can change it.

**Cache vs user data:** everything the index holds is a **cache**, rebuildable from the images themselves. A version mismatch
can simply mean "rebuild", with no migration code. Data the *user* creates (keep/drop marks, manual labels, favourites) is different:
it lives in its own small file (it shows up in phase 7) that is never touched by a rebuild and gets proper migrations.

---

## Phase 1 — Window, Vulkan bring-up, measuring startup

**Goal:** a window that clears to a colour, with startup time measured.

**Learn:** instance/device/queue creation, swapchain, frames in flight, synchronization2, dynamic rendering,
the validation layers, Tracy.

**Steps**
- [ ] Window (GLFW for now). Vulkan 1.4 instance, but only *require* features from 1.3 (see decision log).
- [ ] Pick the physical device; find a graphics+present queue and, if there is one, a **dedicated transfer queue** (needed in phase 5).
- [ ] Swapchain, recreate it on resize, 2 frames in flight, timeline semaphores or fences.
- [ ] Dynamic rendering: clear the screen. Validation layers on in Debug, with zero warnings.
- [ ] Integrate **Tracy**. Add zones around: process start, window created, instance, device, swapchain, first present.
- [ ] Render **on demand**: wait for events (`glfwWaitEvents`), redraw only when something changed.
- [ ] Avoid the white flash: show the window only after the first frame is ready (or clear it to the background colour as early as possible).

**Done when:** a dark window opens, resizes cleanly, uses ~0% CPU when idle, and you know where each millisecond of startup goes.

**Pitfalls:**
- **Implicit layers** (Steam overlay, OBS, Discord, RivaTuner and so on) can add tens of ms to `vkCreateInstance`. Measure
  with and without them (`VK_LOADER_DEBUG=all` shows what loads).
- The first `vkCreateGraphicsPipelines` without a pipeline cache can be slow. Save the cache to disk from the start.

**Reading:** vkguide.dev (the modern-Vulkan parts); the Khronos *Vulkan Guide* (docs.vulkan.org) on synchronization;
Sascha Willems' examples on dynamic rendering; the Tracy manual.

---

## Phase 2 — Single-image viewer

**Goal:** `imgmap.exe some.png` shows the image with smooth zoom and pan. That's already a usable viewer.

**Learn:** image decoding, staging buffers, image layouts and barriers, mipmap generation, samplers,
a 2D camera, a textured-quad pipeline (the main building block of the whole app).

**Steps**
- [ ] Decode with `stb_image` on a **worker thread**. The main thread opens the window in the meantime.
- [ ] Upload: staging buffer → `vkCmdCopyBufferToImage` → generate mipmaps with `vkCmdBlitImage` → sample.
- [ ] Textured-quad pipeline: per-quad data (position, size, UV rect, texture index) in a storage buffer, vertices generated in the
      vertex shader from `gl_VertexIndex`. Make it **instanced from day one**, even with one quad.
- [ ] Camera: world → screen transform, zoom around the cursor, pan by dragging, an animated "fit to window", 1:1 pixel zoom.
- [ ] Smooth zoom: animate towards a target scale (exponential smoothing). This is where the app starts to *feel* right.
- [ ] Filtering: trilinear when zoomed out; at 1:1 and beyond, choose between nearest (pixel peeping) and linear. Make it a toggle.
- [ ] EXIF orientation (stb_image ignores it: read the orientation tag yourself or with a tiny EXIF parser).
- [ ] Next/previous image in the same folder (natural sort order), **prefetch the neighbours** on worker threads.
- [ ] Colour: treat 8-bit images as sRGB textures (`VK_FORMAT_R8G8B8A8_SRGB`) so filtering happens in linear space. Decide
      your swapchain format now (see the HDR note in phase 13).
- [ ] Transparent images: a checkerboard behind them.

**Done when:** opening a typical screenshot meets the cold-start budget, and zoom/pan feels smooth (no hitching while
zooming, no visible shimmer when zoomed out thanks to the mipmaps).

**Pitfalls:** blitting needs `VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT` for the format; wrong image layout
transitions (the validation layers will tell you); 16-bit and CMYK images in stb_image.

---

## Phase 3 — Being a real Windows app

**Goal:** it can replace the Photos app for everyday use.

**Learn:** Win32 basics (even through GLFW you'll need native calls), inter-process communication, the registry, DPI.

**Steps**
- [ ] **Single instance:** a named mutex plus a named pipe (or `WM_COPYDATA`). The second process sends the path and exits.
      Measure the "already running" budget.
- [ ] Optional: keep the process resident (tray icon or just hidden) after the last window closes, so the next open is warm.
- [ ] File associations: register a ProgID under `HKCU\Software\Classes` and add it to `OpenWithProgids` for your extensions.
      (Windows 11 makes the user pick the default app in Settings; you can't force it, and you shouldn't try.)
- [ ] Drag and drop a file onto the window. Per-monitor DPI awareness. Fullscreen toggle.
- [ ] Delete to the recycle bin (`IFileOperation`), copy the image to the clipboard, "show in Explorer".
- [ ] Error display: a broken file shows a placeholder and a message, it doesn't crash.

**Done when:** you set it as your default image viewer and use it for a week. Write down everything that annoyed you.

**Reading:** Handmade Hero's first episodes are a good Win32 platform-layer primer; MSDN pages on named pipes and on file
associations ("How to register an application for a file type").

---

## Phase 4 — The map: dots and a camera that scales

**Goal:** load `items.bin` + `layout.bin` and show 2k (then a synthetic 100k–1M) points that you can zoom and pan smoothly.

**Learn:** instancing at scale, SDF shapes in fragment shaders, floating-point precision, spatial indexing.

**Steps**
- [ ] Draw every item as an instanced quad whose fragment shader draws an anti-aliased **SDF circle** (smoothstep on the distance).
- [ ] Positions in **double** on the CPU. Each frame, upload positions **relative to the camera** as floats.
      Test: zoom 10⁶× into one point and check that it doesn't jitter.
- [ ] A **uniform grid** first for hit-testing (hover, click), then a **quadtree** (or a linear quadtree on Morton-sorted points).
      Compare them on the real clumpy UMAP data. Which is faster, and why?
- [ ] Cull on the CPU with the spatial index, or just upload everything and let the GPU do the work. Measure both at 1M points.
- [ ] Hover highlight and click selection.
- [ ] Generate a synthetic 1M-point layout (random clusters) to test performance.

**Done when:** 1M dots render within budget, and hit-testing is under 0.1 ms.

**Reading:** *Real-Time Collision Detection* (Ericson), the chapter on spatial partitioning; Inigo Quilez's articles on 2D SDFs;
anything on Morton/Z-order codes.

---

## Phase 5 — Thumbnail streaming and the signature transition ★

**Goal:** zooming into the map shows thumbnails, then full images; opening an image places the camera on it *inside* the map.
This is the heart of the app.

**Learn:** descriptor indexing ("bindless"), texture memory management, the transfer queue and queue ownership transfers,
GPU block compression (BC7), job systems and lock-free queues, level-of-detail selection.

**Steps**
- [ ] **Thumbnail pack:** a Python step (for now) writes all thumbnails as **BC7** with mips into one file plus an index
      (offset, size, dimensions). The C++ app memory-maps it. Uploading then means copying bytes, with no decoding.
- [ ] **Texture pool:** fixed-size slots per level (e.g. 64 px and 256 px pools as texture arrays, or one big array of textures
      through descriptor indexing). Full-resolution images get their own textures. **LRU eviction** with a VRAM budget.
- [ ] **Descriptor indexing:** one large descriptor array, the per-quad data carries a texture index.
      (`descriptorBindingPartiallyBound`, `runtimeDescriptorArray`, `shaderSampledImageArrayNonUniformIndexing`.)
- [ ] **Level-of-detail selection** each frame: for each visible item, the size on screen → the needed level (dot / 64 / 256 / full).
      Missing levels show the best one already loaded (never a hole).
- [ ] **Streaming:** a priority queue of requests (sorted by on-screen size and distance from the screen centre), worker threads,
      uploads on the transfer queue, a timeline semaphore to say when they're ready. Throttle uploads per frame.
- [ ] Write your own small **job system** (a thread pool plus a queue). It's a good learning exercise; check it with Tracy.
- [ ] **The transition:** the opened image *is* an item on the map. "Viewer mode" = the camera fitted to it, everything else hidden.
      Zooming out fades in the neighbours and the map. Test with an image that's in `items.bin` (unknown images come in phase 8).
- [ ] Optional, but worth it: if the GPU supports `hostImageCopy`, compare it with the staging buffer path.
- [ ] Huge images: above a threshold (e.g. 8K), cut them into **tiles** with a pyramid of levels and stream only the visible tiles.
      (This can wait until a big image actually annoys you.)

**Done when:** you can fly over the whole prototype archive with no hitches, VRAM stays under its budget, and
open-image → scroll out → map feels like one continuous motion.

**Pitfalls:** descriptor update rules with update-after-bind; leaving a texture's slot before the GPU is done with it
(wait for the frame's fence, or delay freeing by N frames); an upload flood on fast zooms (cancel stale requests).

**Reading:** the Vulkan descriptor-indexing sample (Khronos Vulkan-Samples); Nathan Reed's "Understanding BCn texture compression
formats"; the `bc7enc_rdo` README; any article on "virtual texturing" (for the tiles).

---

## Phase 6 — Text and minimal UI

**Goal:** filenames, a search box, an info overlay, cluster labels on the map.

**Learn:** font rasterization, glyph atlases, UTF-8, text layout basics, signed distance fields for text.

**Steps**
- [ ] `stb_truetype`: rasterize glyphs into an atlas **on demand** (a glyph is added the first time it's used). Text = textured
      quads through the same pipeline as thumbnails.
- [ ] UTF-8 decoding into codepoints (Czech characters in filenames!), kerning, line height, left/centre alignment, truncation with "…".
- [ ] HUD: filename, resolution, zoom %, index in folder. Fades out when idle.
- [ ] Search box: `WM_CHAR` / GLFW char callback, a cursor, backspace, select all. It filters filenames for now; it gets semantic search in phase 8.
- [ ] **MSDF** for labels that live in the world and scale with the map: generate an atlas with `msdf-atlas-gen`, write the
      median-of-three shader. Compare its quality with the stb_truetype text at large and tiny sizes.
- [ ] Decide on ImGui: debug/settings panels only, or not at all (see the decision log).

**Done when:** the text is crisp at every DPI and zoom level, and the search box filters the map live.

**Reading:** Chris Green (Valve), "Improved Alpha-Tested Magnification for Vector Textures and Special Effects" (2007);
Viktor Chlumský's master's thesis on multi-channel distance fields (the `msdfgen` README links it).

---

## Phase 7 — The library: indexing in C++

**Goal:** the app builds and maintains its own index; the Python baker is no longer needed for thumbnails and metadata.

**Learn:** file-system scanning, change detection, file identity, crash-safe writes, serialization and versioning.

**Steps**
- [ ] Decide where the index lives (global in `%LOCALAPPDATA%`, or per library folder). Record it in the decision log.
- [ ] **Take over the phase 0 files:** the C++ indexer now writes `items.bin` and the thumbnail pack in the same formats Python did
      (bump the version if something has to change). Keep it all in memory. Save with "write temp file → flush → rename over".
      (Switch to SQLite later if you need concurrent writers or full-text search.)
- [ ] **On a version mismatch, rebuild** the cache files rather than migrating them.
- [ ] **User data file** (`user.bin` or a small text format such as JSON): keep/drop marks, manual labels, favourites, keyed by
      **content hash** so they survive moves and rebuilds. This one is never rebuilt automatically: give it a stable format and
      migrations, and back it up before every format upgrade.
- [ ] **Identity:** (path, size, mtime) as the fast "unchanged" check; NTFS file ID to detect moves; partial hash
      (size + first and last 64 KB, xxHash3) to find candidates, full hash to confirm.
- [ ] Scanning: recursive enumeration of library folders on worker threads, plus a check of directory mtimes at startup.
- [ ] Watching: `ReadDirectoryChangesW` on the library folders. Every image opened through the app is added automatically.
- [ ] Thumbnail generation in C++: decode (switch to **libjpeg-turbo** here; its scaled decoding at 1/2, 1/4, 1/8 makes thumbnails
      cheap), resize, BC7 encode (`bc7enc_rdo`), append to the pack.
- [ ] Pack maintenance: deleted items leave holes; compact the file occasionally.
- [ ] Indexer status in the HUD ("indexing 312 / 4000").

**Done when:** you point the app at a new folder and it shows up on the map (still with Python-made positions for now, or new
images in a "not placed yet" strip), and killing the process mid-index never corrupts anything.

---

## Phase 8 — Embeddings in C++

**Goal:** the app computes CLIP embeddings itself, finds similar images, and supports text search.

**Learn:** neural network inference in practice, ONNX, image preprocessing that matches training, SIMD, numerical validation.

**Steps**
- [ ] **Choose the model** (ViT-L-14 like the prototype, or something faster: MobileCLIP2, SigLIP2-B, ViT-B-16). Compare speed and the
      "feel" of the neighbours on your own archive in Python first. Store a **model ID** with every embedding.
- [ ] Export the image and text encoders to ONNX from Python (`torch.onnx.export`). Write down the exact input/output names and shapes.
- [ ] Integrate **ONNX Runtime**, loaded lazily (delay-loaded DLL or a separate `--index` worker process) so it never touches startup.
- [ ] Preprocessing in C++: resize (bicubic, matching PIL/torchvision), centre crop, normalize with the model's mean/std.
- [ ] **Validate** against the reference embeddings from phase 0: cosine similarity > 0.99 for every image. Don't continue until it is.
- [ ] Text side: the tokenizer (CLIP's BPE, or the model's own), the text encoder, embedding a search query.
- [ ] Storage: an mmapped `embeddings.bin` (fp16, rows aligned to 64 bytes).
- [ ] **Brute-force search** with SIMD (AVX2) and threads. Measure 100k × D. Then a **kNN graph** (k ≈ 15–30) precomputed at index time.
- [ ] "Similar images" strip for the selected image, from the kNN graph. Text search in the search box: highlight matches on the map, fly to the best one.
- [ ] Unknown image opened → embed it right away (~10–30 ms on GPU) → place it (phase 9) or show it without a map until that's done.

**Done when:** the C++ results match Python, text search works, and indexing new folders needs no Python at all.

**Pitfalls:** a slightly different resize filter silently shifts every embedding (that's why the validation step exists);
fp16 overflow in custom code; the ONNX Runtime DLL size (keep it out of the core exe).

---

## Phase 9 — Layout in C++

**Goal:** the app computes and maintains its own 2D layout. Python is fully gone.

**Learn:** dimensionality reduction (how UMAP actually works), stochastic gradient descent, Procrustes alignment, animation.

**Steps**
- [ ] Read how UMAP works (the PAIR article first, then the paper). Reuse the kNN graph from phase 8.
- [ ] Implement UMAP's optimisation yourself (fuzzy graph weights + SGD with negative sampling). Check your output visually against
      `umap-learn` on the same data. (`umappp` is the fallback if this drags on.)
- [ ] **Incremental placement:** a new point goes to the weighted average of its kNN neighbours, then a few optimisation steps with the old
      points fixed in place.
- [ ] **Quality measure:** the share of each point's true kNN neighbours that are also its 2D neighbours. Track it as items are added.
- [ ] **Full re-layout:** started from the current positions, aligned to the old layout with Procrustes (no flipping or rotating),
      **animated** from the old positions to the new ones. Triggered by the quality measure or by the user.
- [ ] Overlap reduction at thumbnail zoom levels (size from nearest-neighbour spacing like the prototype, or snapping to a grid).

**Done when:** adding 100 images places them sensibly without moving anything else, and a full re-layout is an animation, not a jump.

**Reading:** McInnes, Healy, Melville, "UMAP: Uniform Manifold Approximation and Projection" (2018); Coenen & Pearce,
"Understanding UMAP" (Google PAIR); the umap-learn documentation, "How UMAP works".

---

## Phase 10 — Zoomed-out visuals: merging and blobs

**Goal:** the README's ideas: images merging into representatives as you zoom out, density blobs coloured by their images.

**Learn:** hierarchical clustering, level of detail driven by continuous parameters, offscreen rendering, float render targets.

**Steps**
- [ ] **Merge tree:** agglomerative clustering on the 2D positions; each merge records its distance and picks a representative
      (the image closest to the centroid of its embeddings).
- [ ] At zoom scale s, collapse nodes whose merge distance × s is below a pixel threshold. Children animate towards the parent and fade.
- [ ] **Density blobs:** draw dots as Gaussians, additively, into a low-resolution fp16 offscreen target (density + accumulated colour).
      A full-screen pass thresholds and shades the result (metaballs).
- [ ] Representative images (blurred, maybe) on top of the blobs.

**Done when:** zooming from the whole map down to a single image never shows a jarring switch.

**Reading:** Vladimir Agafonkin, "Clustering millions of points on a map with Supercluster" (Mapbox blog).

---

## Phase 11 — Labels, OCR, better search

**Goal:** the map labels itself, and screenshots can be found by the text inside them.

**Steps**
- [ ] **Evaluate Mirage first** (Cactus Compute, Apache-2.0, ~22 MB, one pass gives scene description, objects + boxes, OCR, relations
      as JSON; own runtime with Windows x64 builds, not ONNX). In Python (`pip install cactus-compute`, `cactus.Mirage().describe()`)
      on 50–100 images from the test corpus, check:
      - **Speed** on your CPU per image (the published 74 ms is a phone NPU; no desktop or GPU numbers exist). Extrapolate to 100k images.
      - **OCR on screenshots:** input is letterboxed to 512 px, so small UI text may be lost. Does "LNK2019"-style text come out?
        Compare against Windows OCR / PaddleOCR on the same images. Latin script only.
      - **Label quality:** aggregate its object/scene words per cluster (c-TF-IDF). Are they good enough to replace the VLM step below?
      - **Busy images:** reportedly capped at 64 object / 32 text proposals.
      Outcome decides whether it replaces the VLM labelling step, adds per-image tags/boxes alongside it, or is dropped.
      If kept: run it in the indexer worker process (never the core exe), store its output in the rebuildable cache keyed by model ID,
      compactly (word IDs, int16 boxes) rather than raw JSON. Record the result in the decision log.
- [ ] **OCR:** Windows OCR (`Windows.Media.Ocr`, zero dependencies) or PaddleOCR/RapidOCR models through ONNX Runtime (cross-platform).
      Store the text per image.
- [ ] **Text search over OCR + filenames.** This is probably the moment SQLite with FTS5 earns its place. Otherwise write a small inverted index.
- [ ] **Hybrid search:** combine the text-match score and the CLIP score.
- [ ] **Labels:** for each merge-tree node above some size, have a vision-language model (llama.cpp with SmolVLM / Qwen-VL / Moondream)
      describe a few representatives as **short tags**; pick the tag that best distinguishes the node from its neighbours
      (c-TF-IDF style). Coarse labels appear zoomed out, fine ones zoomed in (MSDF text from phase 6).

**Done when:** searching "LNK2019" finds that screenshot, and the map's labels are distinct from each other.

---

## Phase 12 — Comparing images, multiple windows

**Steps**
- [ ] Two images side by side, synced zoom/pan.
- [ ] Wipe slider, difference heatmap (same-size or near-duplicate pairs; decide what to do otherwise), similarity score.
- [ ] Near-duplicate finder: pairs from the kNN graph above a threshold, reviewed one by one with keep/delete.
- [ ] **Multiple windows:** per-window state (surface, swapchain, camera, input) separated from shared state (device, texture pool, library).
      Ideally you've kept this separation since phase 1.

---

## Phase 13 — Later / open-ended

- **HDR:** an HDR swapchain colour space (`VK_EXT_swapchain_colorspace`, scRGB or HDR10), linear fp16 rendering, tone mapping for SDR displays;
  formats such as EXR, JPEG XL, AVIF, Ultra HDR gain-map JPEGs.
- **Video:** thumbnails and hover previews first (FFmpeg libraries), full playback much later (or Vulkan Video, as a learning project).
- **More formats:** WIC as a catch-all on Windows (HEIC, RAW), or libwebp/libavif/libjxl.
- **Multiplatform:** Linux first (Wayland/X11, inotify instead of `ReadDirectoryChangesW`), macOS via MoltenVK.
- **Your own ViT in Vulkan compute:** replace ONNX Runtime for CLIP with your own matmul / layernorm / softmax / GELU kernels,
  validated against the phase 0 references. Big, but probably the best GPU-compute learning project in here.
- **Approximate search** (HNSW, PCA + binary codes) once the library grows past ~1M images.

---

## Working with Claude on this

This is a learning project, so Claude should explain, review and answer questions, not write the code. Good ways to use it:
- "Explain X before I start phase N" (e.g. queue ownership transfers, the UMAP loss, BC7 modes).
- "Review my `Streaming.cpp` for bugs / sync issues / API misuse" after you've written it.
- "Here's a validation error / a Tracy capture / weird output, help me reason about it."
- "I'm deciding between A and B for this, what are the trade-offs?"

---

## Decision log

Format: date — decision — reason. Revisit entries when the reason stops being true.

- 2026-12-06 — Vulkan 1.4 instance, but core paths use only what 1.3 offers; 1.4 features (`hostImageCopy`, push descriptors) are optional. — Keeps MoltenVK/older drivers possible.
- 2026-12-06 — Custom binary metadata store first, SQLite only if needed (concurrent writers, FTS). — All the data lives in RAM anyway; learning serialization.
- 2026-12-06 — Identity: (path, size, mtime) → NTFS file ID → partial hash → full hash. — Avoid hashing every file.
- 2026-12-06 — Index files (`items.bin`, `layout.bin`, embeddings, thumbnail pack) are caches: a version mismatch means rebuild. User-created data lives in a separate file with real migrations. — No migration code for regenerable data; user work is never lost.
- 2026-12-06 — Linear colour pipeline, sRGB textures, single place for output conversion. — Makes HDR possible later.
- _(phase 6)_ ImGui: debug-only / panels / not at all — ?
- _(phase 7)_ Index location: global / per library — ?
- _(phase 8)_ CLIP model: ? — ?
- _(phase 11)_ Mirage: replaces VLM labels / adds per-image tags and boxes / dropped — ?
