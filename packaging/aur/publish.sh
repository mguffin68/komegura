#!/bin/bash
# Publishes the version in ../PKGBUILD to the AUR. Run it on Arch after that
# version's release is on GitHub. Needs an AUR account with your SSH key, and
# pacman-contrib for updpkgsums. It shows the change and asks before it pushes.
set -euo pipefail
cd "$(dirname "$0")"

version=$(sed -n 's/^pkgver=//p' ../PKGBUILD)
if [[ ! -f ../../LICENSE ]] || grep -q '^license=(custom)' PKGBUILD; then
  echo "Choose a licence first: add LICENSE and name it in both PKGBUILD files." >&2
  exit 1
fi

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git clone ssh://aur@aur.archlinux.org/komegura.git "$work/komegura"
cp PKGBUILD "$work/komegura/"
cd "$work/komegura"
sed -i "s/^pkgver=.*/pkgver=$version/" PKGBUILD
updpkgsums
makepkg --syncdeps --cleanbuild
makepkg --printsrcinfo > .SRCINFO

git add PKGBUILD .SRCINFO
git diff --cached
read -rp "Publish komegura $version to the AUR? [y/N] " answer
[[ $answer == [yY] ]] || exit 1
git commit -m "Update to $version"
git push origin HEAD:master
