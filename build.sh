#!/usr/bin/env bash
# Builds an EC checkout in the pinned environment of one target in targets/,
# with podman or docker, and prints the path of its ec.bin.
#
#   build.sh --target <target> [--repro] [--dirty] [--zephyr-patch <name>] <checkout> <project>
#
# --repro stamps the build with Framework's build user and host, as a
# shipped image carries; without it the stamp is this machine's, so a local
# image cannot pass for theirs. A checkout with changed or untracked files
# is refused unless --dirty is given. --zephyr-patch applies
# patches/<name>.patch to the target's Zephyr for this build only.
set -euo pipefail

usage() { echo "usage: $0 --target <target> [--repro] [--dirty] [--zephyr-patch <name>] <checkout> <project>" >&2; exit 2; }
target= repro=0 dirty=0 patch=
while [ $# -gt 0 ]; do
	case $1 in
	--target) target=${2:-}; shift 2 ;;
	--repro) repro=1; shift ;;
	--dirty) dirty=1; shift ;;
	--zephyr-patch) [ -z "$patch" ] && [ -n "${2:-}" ] || usage; patch=$2; shift 2 ;;
	-*) usage ;;
	*) break ;;
	esac
done
[ -n "$target" ] && [ $# -eq 2 ] || usage
here=$(cd "$(dirname "$0")" && pwd)
pins=$here/targets/$target
[ -f "$pins" ] || { echo "no target $target in $here/targets" >&2; exit 1; }
[ -z "$patch" ] || [ -f "$here/patches/$patch.patch" ] || { echo "no patch $patch in $here/patches" >&2; exit 1; }
checkout=$(cd "$1" && pwd)
project=$2

# zmake's own test for a dirty tree, which appends `+` to the version string
# and so moves every byte after it.
if [ $dirty -eq 0 ] && [ -n "$(git -C "$checkout" ls-files --modified -o --exclude-standard)" ]; then
	echo "$checkout has changed or untracked files; --dirty builds it anyway" >&2
	exit 1
fi

# The release number lives only in the CI matrix, which each version bump edits.
version=$(sed -n "s/.*{ name: $project,.* ver: \"\([^\"]*\)\".*/\1/p" \
	"$checkout/.github/workflows/zephyr-build.yml")
[ -n "$version" ] || { echo "$project has no version in the CI matrix" >&2; exit 1; }

engine=$(command -v podman || command -v docker) || { echo "needs podman or docker" >&2; exit 1; }
build_args=()
while IFS='=' read -r key value; do
	case $key in '' | '#'*) continue ;; esac
	build_args+=(--build-arg "$key=$value")
done < "$pins"
image=fwk-ec-build:$target
"$engine" build -q "${build_args[@]}" -t "$image" "$here" >/dev/null
if [ -n "$patch" ]; then
	# Zephyr belongs to root in the image while builds run as the caller, and the
	# target's image has to stay what verify.sh checks.
	"$engine" build -q -t "$image-$patch" -f - "$here/patches" >/dev/null <<-EOF
		FROM $image
		COPY $patch.patch /tmp/
		RUN git -C /src/third_party/zephyr/main apply /tmp/$patch.patch
	EOF
	image=$image-$patch
fi

if [ "$(basename "$engine")" = podman ]; then
	owner=(--userns=keep-id)
else
	owner=(--user "$(id -u):$(id -g)")
fi
if [ $repro -eq 1 ]; then
	stamp=(--hostname ip-172-26-3-226 -e LOGNAME=lotus -e USER=lotus)
else
	stamp=(--hostname "$(hostname)" -e LOGNAME="$(id -un)" -e USER="$(id -un)")
fi
# zmake reads the commit through git, and a worktree's history sits in the
# repository it was added from, at the path its .git file names.
git_dir=$(git -C "$checkout" rev-parse --path-format=absolute --git-common-dir)

"$engine" run --rm "${owner[@]}" "${stamp[@]}" \
	-v "$checkout:/src/platform/ec" -v "$git_dir:$git_dir" -w /src/platform/ec \
	"$image" sh -c 'rm -rf build && python3 -m zmake --modules-dir /opt/modules \
		--zephyr-base /src/third_party/zephyr/main build -t coreboot-sdk -v "$0" "$1"' \
	"$version" "$project" >&2
echo "$checkout/build/zephyr/$project/output/ec.bin"
