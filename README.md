# yuvplayer (xygnal fork)

> This repository is based on the previous windows repository https://github.com/Tee0125/yuvplayer. Thanks to the original author [Tee0125](https://github.com/Tee0125).<br>
> The new functions is implemented such as **.y4m support** and improved **YUV size detection**. 

## Fork Additions
- **Y4M** file support
- **YUV size detection** logic is improved
- **speed of play** is accelerated

## Build with MSBuild Tools (freeware ??)
1. Download `vs_BuildTools.exe` from https://visualstudio.microsoft.com/downloads/ (bottom of page)
2. Install with **Desktop development with C++** → select:
   - MSVC build tools for x64/x86 (latest)
   - C++ ATL for x64/x86 (latest)
   - C++ MFC for x64/x86 (latest)
3. Open **Developer Command Prompt for VS** from Start menu
4. Build:
   ```bat
   msbuild yuvplayer.vcxproj -p:Configuration=Debug
   :: or Release
   msbuild yuvplayer.vcxproj -p:Configuration=Release
   ```
5. Run `Debug\yuvplayer.exe` or `Release\yuvplayer.exe` and open/drag a `yuv`/`y4m`/`raw` file.

---

# yuvplayer (upstream)

Lightweight YUV player supporting various YUV formats.

### Supporting Format
- **Planar:** YUV420 (YV12), YUV422 (YV16), YUV444, RGB16, RGB24, RGB32
- **Interleaved:** NV12, NV21, UYVY, VYUY

### Features
- Zoom (4:1 ~ 1:4)
- Save frame as YUV/BMP

### Hotkeys
| Key | Action |
|-----|--------|
| → | Frame forward |
| ← | Frame backward |
| ↑ | Zoom in |
| ↓ | Zoom out |
| p / Space | Play/Pause |
| o | Open file |
| g | Go to frame |
| q | Exit |
| 2 | 2160p (UHD) |
| 1 | 1080p (FHD) |
| 7 | 720p (HD) |
| 5 | 540p |
| 3 | 360p |

### Mouse
| Input | Action |
|-------|--------|
| Left button drag | Pan the view (when the frame is larger than the view) |
| Wheel up | Zoom in |
| Wheel down | Zoom out |
| Horizontal wheel / tilt | Ignored |

### Filename Detection

For raw YUV files, the player infers the color format and resolution from the filename (case-insensitive). `.y4m` files use the Y4M header (`W`, `H`, `C`) instead.

#### Color format
Checked in this order:

1. `nv12` → NV12
2. `444` → YUV444, or YUV444 10-bit LE if `p10le` or `10b` is also present
3. `422` → YUV422, or YUV422 10-bit LE if `p10le` or `10b` is also present
4. `420` → YUV420, or YUV420 10-bit LE if `p10le` or `10b` is also present
5. `p10le` or `10b` without `420`/`422`/`444` → YUV420 10-bit LE
6. otherwise → YUV420

Examples:

| Filename | Color format |
|----------|--------------|
| `sample_420.yuv` | YUV420 |
| `sample_422_10b.yuv` | YUV422 10-bit LE |
| `sample_444_10b.yuv` | YUV444 10-bit LE |
| `sample_nv12.yuv` | NV12 |
| `sample_10b.yuv` | YUV420 10-bit LE |
| `sample.yuv` | YUV420 (default) |

#### Width / height
Checked in this order:

1. Known resolution tokens: `3840x2160` / `2160p`, `1920x1080` / `1080p`, `1280x720` / `720p`, `960x540` / `540p`, `640x360` / `360p`
2. Keywords: `qhd` → 2560x1440, `qvga` → 320x240, `sif` → 352x240, `cif` → 352x288
3. Generic `WIDTHxHEIGHT` (for example `640x480` or `1920X1080`)
4. If no resolution is found, the file size is compared with candidate resolutions using the detected color format; if several match, the selection dialog is shown
5. If nothing matches (or the dialog is canceled), the default is 352x288

Examples:

| Filename | Width x height |
|----------|----------------|
| `sample_420_1920x1080.yuv` | 1920x1080 |
| `sample_420_1080p.yuv` | 1920x1080 |
| `sample_420_qhd.yuv` | 2560x1440 |
| `sample_420_640x480.yuv` | 640x480 |
| `sample_420_416x240.yuv` | 416x240 |
| `sample_420_352x288.yuv` | 352x288 |

Combined examples:

| Filename | Detected |
|----------|----------|
| `sample_422_10b_1280x720.yuv` | 1280x720, YUV422 10-bit LE |
| `sample_nv12_3840x2160.yuv` | 3840x2160, NV12 |
| `sample_444_10b_1080p.yuv` | 1920x1080, YUV444 10-bit LE |
| `sample_420_10b_qhd.yuv` | 2560x1440, YUV420 10-bit LE |
