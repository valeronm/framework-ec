# Builder

Builds Framework's Zephyr EC firmware in a container whose every input is
pinned, and proves it by rebuilding Framework's shipped releases byte for
byte. Once a release reproduces, an image built from a branch on top of it
can differ from what Framework ships only by that branch's own commits and
a Zephyr patch named for the build.

This branch holds no EC source. Check it out beside an EC checkout:

    git worktree add ../builder builder

## Why it is needed

The EC branches do not say how a release is built. Each branch's `west.yml`
names chromium's Zephyr, which cannot build Framework's boards, and the CI
file names a Zephyr branch whose public head cannot build them either. The
toolchain is unstated. The inputs pinned here were found by matching builds
against a dump of a laptop's flash.

## Use

Needs podman or docker.

    ./build.sh --target sakura-20260429 ../sakura-3.0.4 sakura
    ./verify.sh

`build.sh` builds the checkout and prints the path of its `ec.bin`. With
`--repro` it stamps Framework's build user and host, as their images carry;
without it the stamp names the machine that built it.

`verify.sh` rebuilds every release in `releases` on its target and checks
it. Run it after changing a pin or the Dockerfile, before trusting an image.

## Patching Zephyr

A fix the target's Zephyr snapshot lacks is kept in `patches/`, as the
upstream commit in `git format-patch` form, and goes into a build only when
named:

    ./build.sh --target sakura-20260429 --zephyr-patch pwm-npcx-word-check ../sakura-3.0.4 sakura

The build stops if the patch does not apply. The image's version string does
not show the patch, so put it in the file name of any copy you keep.

`pwm-npcx-word-check` is for an RW that crashes as it starts after a jump
from RO. The PWM driver's init writes a test value to the prescaler, which
takes no write while the PWM is on, and asserts when RO left it on. The patch
turns the PWM off first.

## Adding a target

A target in `targets/` names the Zephyr snapshot, the coreboot-sdk builds
and the module commits one EC branch builds with. It counts only once a
release builds on it to the hashes of the shipped image, which
`image_hashes.py` gives for a dump of the flash; add that line to
`releases`. A flash size `image_hashes.py` has no layout for is refused.

The build date is not pinned, so two builds of one commit differ in it;
`image_hashes.py` masks it.
