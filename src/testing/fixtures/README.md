# Test fixtures

Copied on 2026-12-18 from Clipforge's `src/media/fixtures` (generated there with FFmpeg 9.0.2; no external sources,
no real recordings).

| File | What it is |
|---|---|
| `testsrc-2s-320x240.mp4` | 2 s, 320×240, 25 fps MPEG-4 Part 2 test pattern + 48 kHz AAC sine: a pasted video |
| `still-320x180.jpg` | one 320×180 JPEG test pattern: a pasted image file |

```bash
ffmpeg -f lavfi -i "testsrc=size=320x240:rate=25" -f lavfi -i "sine=frequency=440:sample_rate=48000" \
  -t 2 -c:v mpeg4 -q:v 12 -c:a aac -ac 2 -b:a 32k -movflags +faststart testsrc-2s-320x240.mp4
ffmpeg -f lavfi -i testsrc=s=320x180 -frames:v 1 -pix_fmt yuvj444p -q:v 2 still-320x180.jpg
```

The "unexpected input" cases (a file that is not a video, an unknown file type) are written by the tests themselves
into a temporary folder.
