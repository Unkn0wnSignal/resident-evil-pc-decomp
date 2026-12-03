# Post-processing: PS1-style downsample and CRT

Port addition. Off by default; configured in `config.ini` `[Video]`.

The room pictures are 320x240. On a PS1 emulator the 3D models are drawn at
that same resolution, so they match the backgrounds. Drawing the models at the
window's resolution makes them sharper than the pictures behind them. This
reproduces the emulators' "box downsampling" and an optional CRT look:

1. The game draws the whole frame into an offscreen 4:3 target of
   `320 * InternalScale` x `240 * InternalScale` (default 4x = 1280x960). The
   backend reports that size to the game (`GetBackBufferSize`), so
   `MarniGetRenderScale` and every other caller scale game space to it
   unchanged.
2. `Downsample=1`: the target is box-filtered (exact mean of each
   InternalScale x InternalScale block) down to 320x240. Model edges end up
   antialiased at native resolution; backgrounds stay 1:1.
3. The result is drawn into the window's 4:3 area with a sharp-bilinear
   upscale (crisp pixels, no blur at non-integer scales). `CRT=1` adds
   scanlines (on the 240-line grid), an RGB shadow mask and barrel curvature.

With `Downsample=0` and `CRT=1` the CRT pass reads the full-size target.
With both off nothing changes and no offscreen target is created.

Live switching: the offscreen chain is built at start-up when `Downsample` or
`CRT` is on (or `[Video] LivePostFx=1`, which builds it with both off). Once it
exists, PS1 DOWNSCALE, CRT FILTER and the three strengths are read every frame, so
the menu rows and the F2 hotkey take effect immediately, in the game too. Only
two things need a restart: turning an effect on when there is no chain yet, and
changing INTERNAL SCALE. With the chain built and both effects off, the frame is
still drawn at INTERNAL SCALE and shown with the sharp-bilinear upscale, which is
softer than the unprocessed path; leave `LivePostFx` off unless you want to switch
effects on mid-session.

Notes: HD backgrounds are reduced to 320x240 by the downsample, by design. The
window's own resolution only sets the output size. A screenshot/capture reads
the offscreen target (before the downsample and CRT passes).

Backends: Direct3D 11 (`MarniDX.cpp`) and OpenGL (`MarniDX_GL.cpp`), same
pipeline and same `config.ini` keys. In D3D11 the scene target replaces the
swap chain's render target and depth buffer as the game's draw target; window
resizes only rebuild the swap chain's own target. If any step of setup fails
(target creation, shader compile) the backend logs it and draws directly, as
before.
