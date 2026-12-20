# SkipIntro.asi for Marvel's Spider-Man Remastered

Skips the boot logo movie (PlayStation, Insomniac, Nixxes, Marvel) so the game
goes straight to the title screen. Tested on game version 4.630 under Proton.

## How it works

The boot state machine (`sub_140C57050` in 4.630) picks
`movies/BootSequence/BootSequencePC_{1080p,1440p,4K}.movie` in step 1, gives it
to the movie player, and moves on to step 2. The ASI turns the `jz` that starts
the movie into a `jmp` to "step = 2" (`74 23` becomes `EB 11`), so the movie is
never queued. Step 2 waits only for loading, not for the movie.

Everything else asks the movie player "is the boot movie done?" (state == 0).
With no movie queued the answer is yes from the start, which is the same state
the game reaches after the movie ends normally.

The patch site is found by a byte signature with wildcarded RIP-relative
offsets. The ASI patches only when the signature matches exactly once and the
original bytes are as expected. It writes the result to `SkipIntro.log` next to
the `.asi`.

## Build

```sh
x86_64-w64-mingw32-gcc -shared -O2 -s -Wall -Wextra -static-libgcc -o SkipIntro.asi skipintro.c
```

CI builds every push. Pushing a `v*` tag publishes a release with
`SkipIntro.zip`, which contains only `SkipIntro.asi`.

## Install

Put `SkipIntro.asi` where your ASI loader looks for plugins. The patch must be
applied before the boot sequence starts, so don't use a "load late" option.

- OptiScaler: use the `plugins` folder in the game directory and set
  `LoadAsiPlugins = true` in `OptiScaler.ini`.
- Ultimate ASI Loader: name it `winmm.dll`. `Spider-Man.exe` imports winmm
  directly, so it loads at process start. `version.dll` is not imported by the
  exe, only by DLLs such as Streamline and the upscalers, so it loads later.
  Under Proton add `WINEDLLOVERRIDES="winmm=n,b"` to the launch options.

Use one loader. If two load the ASI, the second copy logs "already patched".

## After a game update

```sh
python3 -I tools/check_signature.py path/to/Spider-Man.exe
```

It checks the same conditions the ASI checks at runtime. If it fails, the
signature needs updating; the ASI itself will leave the game unpatched and say
so in `SkipIntro.log`.
