# XRender and Xft renderer

Heritage uses Xlib for windows and input, Clay for layout, and Picom for compositing. XRender draws the shell into an ARGB pixmap. Xft measures and draws text. SXWM still draws its own title bars. Picking the GLX Picom profile does not change the shell renderer.

## What changed

- Each mapped view keeps its pixmap, graphics context and Xft draw target. Expose events copy the damaged rectangle. Dock hover changes restore and repaint the affected button rectangles, including their reflection. A full redraw still runs for task, status and geometry changes.
- Rounded corners and outlines use a bounded cache of antialiased A8 masks. The orb uses a radial gradient. Reflections and icon textures are cached with their decoded images.
- The open launcher keeps an extra pixmap for the static glass and profile art. At 450 × 478 this costs about 840 KiB of server storage. The cache is released on close or resize. Wallpaper and windows remain live behind the glass.
- Text uses grayscale antialiasing. The new code handles UTF-8 prefix measurement, clipping, basic wrapping, ellipses, shadows and selection. It lacks Pango's complex shaping, bidirectional layout and automatic font fallback. Test your preferred language before switching.
- This build needs XRender 0.10 or later and a 32-bit ARGB visual. The shell does not link Cairo, Pango, GTK or GDK. The SVG loader, other apps and desktop profile can still use these libraries separately.

## X11 frame and input updates

SXWM reuses a graphics context and three client buffers for the top and bottom strips, vertical edges and buttons. The shaped frame keeps a server pixmap for exposure repair. A title or icon change repaints the top strip. Changing focus redraws all four borders. A button hover redraws just the changed buttons. Repeated pointer movement within one control avoids the window-tree query, title lookup and pixel transfer. The WM still refreshes stacking on structural events.

For a 1920 × 1080 **outer frame** at four bytes per pixel, the old full upload contained 8,294,400 pixel bytes. The four strips total 373,760 bytes. A single close-button update is 38 × 22 × 4 = 3,344 bytes. These figures describe pixel payload, excluding protocol overhead, Xft text, server memory and compositor work.

Launcher search builds the sorted application list and folded search text once per open menu. Icon file metadata is checked at most once a second on reuse. Changes appear on a subsequent redraw.

### Measured redraw times

[Virtual X11 verification](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53277103521) compared [aa8145a](https://github.com/Dequanjae/gentoo-heritage/commit/aa8145a3e9da555af348d7f02137cb4d5fe4a160) with [7fe2ad3](https://github.com/Dequanjae/gentoo-heritage/commit/7fe2ad3c42f595a998854e8087a1b99d5cca277a). Both ran on the same 1280 × 800 Xvfb server without Picom. Each column reports a separate process. Times are medians of five batches of 100 synchronized operations. Hover alternated between the two pinned dock apps. Full redraws include the entire surface.

| Measurement | Baseline 1 | Updated 1 | Updated 2 | Baseline 2 |
| --- | ---: | ---: | ---: | ---: |
| Dock hover, µs | 157.18 | 53.15 | 54.66 | 157.42 |
| Dock, µs | 157.37 | 74.33 | 76.22 | 150.06 |
| Launcher, µs | 386.58 | 239.94 | 292.64 | 386.37 |
| Settings, µs | 276.71 | 251.28 | 296.65 | 276.35 |
| Peak client RSS, KiB | 14076 | 14080 | 13800 | 14048 |

Averaging each pair gives 66% less time per hover change, 51% less for the full dock and 31% less for the launcher. Settings varied by more than its 1% average change. The harness compared partial dock pixmaps with full redraws and tested SXWM hover and icon preservation separately. These are virtual server measurements. They do not measure physical display latency, GPU stalls or context switches.

### Optional shared pixmaps

The default path uploads textures with XPutImage. To compare large image uploads on a local X server, start a session with `HERITAGE_SHM=1 startx "$HOME/.local/bin/heritage-session"`. Unset the variable for the default. This feature uses the existing libXext dependency. Small icons, the dock, wallpaper destination and final frame pixmaps stay on the standard path.

Only 32-bit textures of at least 262,144 pixels with a compatible ZPixmap layout qualify. Each eligible source uses a private 0600 segment, marked for deletion after the server attaches. The shell fills the buffer before issuing Render operations and never modifies it while the server can read it. The picture and pixmap are released before detaching. Unsupported servers and failed attachments fall back to regular X11. The one-time setup requires extra X synchronization.

In the [first comparison](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53276736835), uploading and compositing a synthetic 1280 × 800 image averaged 3.39 ms with XPutImage and 5.22 ms with a fresh shared pixmap. The final run also favored standard uploads at 4.86 ms versus 9.02 ms shared. The extra setup cost outweighed the copy savings on these Xvfb runners. The test compares pixels on a server with MIT-SHM enabled and on a second server with the extension disabled. These results do not predict GPU upload timing on NVIDIA hardware.

## Native RandR and redraw work

The shared monitor code reads logical monitor geometry on startup and RandR events. The dock still checks power and network status on a timer. SXWM uses title and icon property notifications to invalidate unchanged frames. The shell combines adjacent motion events without crossing input boundaries and merges client-list refreshes within an event batch.

Clay grids keep up to twelve sets of final cell rectangles keyed by dimensions, rows, columns and gap. The dock and Control centre each cache one additional server pixmap for their static layers. At 1280 × 62 and 724 × 548 the extra storage totals about 1.82 MiB while both are open. Each cache is released on resize or close.

### Earlier RandR benchmark

[Verified X11 run](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53275602944) compares [961d33b](https://github.com/Dequanjae/gentoo-heritage/commit/961d33b05eb998717120aed732b524156c76adfd) against [518365d](https://github.com/Dequanjae/gentoo-heritage/commit/518365debc1776cc4f3f116b20dff1a73e53d851). Each process reports the median of five batches of 100 synchronized redraws after warm-up. The Xvfb screen was 1280 × 800 without Picom.

| Measurement | Previous 1 | RandR 1 | RandR 2 | Previous 2 |
| --- | ---: | ---: | ---: | ---: |
| Dock, µs | 155.01 | 122.09 | 120.35 | 161.47 |
| Settings, µs | 485.87 | 447.46 | 428.95 | 508.70 |
| Launcher, µs | 378.39 | 372.33 | 375.67 | 376.88 |
| Peak client RSS, KiB | 13388 | 13384 | 13620 | 13408 |

Averaging the two medians per revision gives 23% less dock redraw time and 12% less Settings redraw time. Launcher results were within 1%. The client RSS measurement excludes the server pixmaps. These figures measure full redraws in a virtual server. Physical NVIDIA performance, monitor hotplug and perceived latency require hardware testing.

The same run used a nested Xephyr server to check the dock position after resizing, previewing a different mode in Settings and reverting. [Gentoo dependency checks](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53275602913) cover package resolution and the kernel exclusion guard.

## Historical Cairo comparison

The [reference](https://github.com/Dequanjae/gentoo-heritage/commit/c28bf0a684b88a0cdaca2dd8e61c992970cd4849) uses Cairo and Pango. Both revisions run the same [harness](../tests/redraw.c) on one 1280 × 800 Xvfb server without Picom. Each surface gets ten warm-up redraws, then five batches of 100 full redraws with an XSync after each. Each process reports the median batch time per redraw. The order is reference, candidate, candidate, reference.

[Xvfb test run](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53177746840) for [b0855fa](https://github.com/Dequanjae/gentoo-heritage/commit/b0855fa48c742c8da7cba69d7e589c5fa9280311). Each column is a separate process.

| Measurement | Reference 1 | Candidate 1 | Candidate 2 | Reference 2 |
| --- | ---: | ---: | ---: | ---: |
| Dock, µs | 326.38 | 181.76 | 181.90 | 422.73 |
| Settings, µs | 617.92 | 366.74 | 316.45 | 553.15 |
| Launcher, µs | 2760.48 | 302.75 | 290.07 | 2898.53 |
| Peak client RSS, KiB | 26544 | 24248 | 24448 | 26696 |

The launcher benefits most from retaining the glass and profile background. The [earlier prototype](https://github.com/Dequanjae/gentoo-heritage/actions/runs/53177406305) without that cache took 2363–2417 µs per launcher redraw on a different runner. Treat cross-run figures as indicative only.

These measurements include the new caching strategy. They describe steady-state redraws, not startup, input latency, display refresh rate or NVIDIA performance. Peak client RSS excludes X server allocations, Picom and GPU memory.

The current harness compares this optimization pass with the previous RandR branch. It needs Xvfb and xauth. Both versions use libXrandr, XRender and Xft.

~~~bash
git worktree add --detach ../heritage-reference aa8145a3e9da555af348d7f02137cb4d5fe4a160
bash tests/redraw.sh ../heritage-reference
~~~

See the [installation and recovery guide](install.md) for update and rollback instructions.

## Image pipeline

The shell and SXWM share `shell/images.c`. WebP is decoded at the target dimensions. [NanoSVG](https://github.com/memononen/nanosvg/tree/239e102ec2c691f2902e20ace2ed36ee4a35cfe6) is vendored with its license in both headers. It supports a subset of SVG. Convert complex artwork with text, filters or embedded images to WebP first.

Install `media-libs/libwebp`. The shared C loader uses the in-memory decoder from [LodePNG](https://github.com/lvandeve/lodepng/tree/62aea78e516f0a0aed6844281f27a405f32cdf46) for PNG icons and profile photos. Its upstream source is vendored unchanged with the .cpp extension renamed to .c. The decoder limits images to 16 megapixels (4096 × 4096) and WebP's maximum side length. libwebp encodes losslessly with exact transparent RGB. The loader validates the result before atomically saving it to `~/.cache/shell/<SHA256>.webp`. This needs no cwebp executable or libpng. Other libraries such as FreeType may independently link libpng.

Identical files share one entry. Changing the content selects a new entry, even after restoring the timestamp. Old entries remain disposable. The original is only read. X11 window icon properties are already raw pixels and need no file conversion.

The shell premultiplies RGBA into ARGB32 and writes native 32-bit pixels directly when the server layout matches, falling back to XPutPixel for other layouts. XRender pictures and reflections are reused across redraws. The wallpaper uses a centered fill transform on the root pixmap. The benchmark figures above predate the image migration.
