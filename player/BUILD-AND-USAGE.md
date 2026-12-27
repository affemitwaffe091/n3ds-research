# Extended MVD Video Player — proof of concept

This experimental fork demonstrates hardware video codecs exposed by Nintendo's original New Nintendo 3DS MVD service. It is not a replacement MVD sysmodule, independent decoder, or Ani3DS hybrid decoder. Original upstream: Core-2-Extreme/Video_player_for_3DS, ebf2b9ad08b8a6a6b26945ae84f1ef8dc6a54197. Research: affemitwaffe091/n3ds-research, c4c360e7bb232d880f39a7700e5cbe1b6659a47d. The recovered MVD client is namespaced and retains libctru attribution/license. The compact presentation extractor is adapted from Ani3DS src/r137_yuv.h (d2b4a97); it does not reconstruct pictures.

## Use

New Nintendo 3DS, original MVD system module, normal 124 MiB application memory mode. Install the separate experimental CIA (title 000400000F5CA100), or launch the 3DSX via a suitable Homebrew Launcher environment. The CIA is the physically tested form. The 3DSX is compiled but its launch/service permissions and available memory are not separately qualified. Original player settings and installed title are unchanged. This fork uses /3ds/Video_player_mvd/ and starts its file browser at /MVD-Test/ (create that directory and copy your own samples there).

Settings 1 / HW decoder: Software, Auto, MVD only, MVD tiled. For VP6/VP8/WebP use MVD only; for native-tiled H.264 use MVD tiled. Disable frame skipping and lower-resolution reconstruction. The active hardware path fails rather than silently switching to software. FFmpeg still demultiplexes media and may inspect/decode during metadata probing; it is not the active video reconstruction backend. Audio uses the original player's software/audio-service path. The default color path is CPU unless the optional selector file /3ds/Video_player_mvd/qual_color_mode.txt contains `ani` (recommended proof-of-concept path). `ani` uses compact display-sized NV12 extraction and MVD postprocessor RGB565; select RGB565 in video settings. `pp` uses full-resolution postprocessing; `y2r` is experimental and not qualified (stalled in testing). VP6 and WebP retain their qualified CPU display conversion. Display geometry is chosen at file open; reopen media after changing display mode.

## Supported scope

VP6.0 and VP6.1 AVI at 320x240, with separate Y and UV orientation correction; VP6F/FLV not qualified. VP8 progressive even dimensions up to 1920x1080 within tested stream limits; ordinary simple lossy WebP (VP8 RIFF chunk, even dimensions, no alpha/animation/VP8L/VP8X) as one retained image. H.264 progressive raster/native 8x4 tiled path, full reconstruction, AVC configuration/Annex B normalization and output PTS tracking. No claim of arbitrary stream/profile/level compatibility. Native tiled H.264 in verification mode detiles a scratch copy solely for full visible NV12 CRCs; display extraction reads the native layout. No hybrid decoder or custom firmware needed. Display conversion uses BT.601 limited-range and center sampling; not general colorimetry support or full-resolution RGB output. Presentation rates refer to frame submissions, not LCD scanout. Audio timing telemetry is not acoustic recording.

## Reproduce the build

Use GNU/Linux, devkitPro/devkitARM (tested compiler 16.1.0), devkitPro tools, `makerom` and `bannertool` on PATH. The upstream bundled headers/static libraries are tracked in the source archive; upstream library rebuild recipes and dependency pins are under library/. Do not mix libraries from arbitrary versions. Build commands:

```sh
export DEVKITPRO=/opt/devkitpro DEVKITARM=/opt/devkitpro/devkitARM
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
make clean
make 3dsx EXT_MVD_VERIFY=1
make cia_normal_ram APP_VER=1159 EXT_MVD_VERIFY=1
```

Extract the source archive into its `player/` directory before running these commands (the upstream Makefile derives the output name from the directory name). Outputs: player.cia and player.3dsx. The published candidate is the CRC-enabled build; `EXT_MVD_VERIFY=0` is optional and not the physically qualified build. The larger memory mode is not needed for this proof of concept. Build tools must be supplied separately; hashes identify the retained artifacts, not a guarantee of byte-identical CIA reproduction on every host.

```sh
cc -std=c99 -O2 -Wall -Wextra -Werror -Iinclude extended-mvd-tests/host_pixels.c -o /tmp/mvd-pixels
/tmp/mvd-pixels
cc -O2 -Wall -Wextra -Werror -Iinclude extended-mvd-tests/ani-scale-test.c -o /tmp/mvd-scale
/tmp/mvd-scale
python3 extended-mvd-tests/reference.py sample.webm > sample.webm.crc.csv
python3 extended-mvd-tests/compare.py sample.webm.crc.csv extended-mvd-frames.csv
```

Session diagnostics in /3ds/Video_player_mvd/: extended-mvd-frames.csv (full visible NV12 CRC before display conversion), qualification.csv, qual_color.csv and lifecycle.csv. They are overwritten by later sessions. Preserve them before another test. Full source and tests are included, not private media or firmware. See TEST-RESULTS.md for actual evidence and limitations.

## Attribution / publication

Big Buck Bunny (c) 2008 Blender Foundation, www.bigbuckbunny.org, CC BY 3.0. Test fixture generation scripts use the Blender source movies from https://download.blender.org/peach/bigbuckbunny_movies/BigBuckBunny_640x360.m4v.zip and https://download.blender.org/demo/movies/BBB/bbb_sunflower_1080p_60fps_normal.mp4.zip. License: https://creativecommons.org/licenses/by/3.0/. VP6 samples obtained locally from https://samples.ffmpeg.org/V-codecs/VP6/; not redistributed. The source preserves upstream GPLv3 and libctru notices. Review bundled dependency source/notice obligations before public binary distribution. No Nintendo system module or private media is included in the prepared test package.
