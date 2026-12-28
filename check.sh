#!/bin/bash
# Checks the official libraries in the folders here, and then the list: every package can be installed and used, and its
# tests pass. Needs kurz on the PATH.
cd "$(dirname "$0")" || exit 1
list=$PWD/list.txt failed=0
problem() { echo "FAILED $*"; failed=1; }
names=$(tr -d '\r' < "$list" | grep -v '^#' | awk 'NF { print $1 }')
[ "$names" = "$(LC_ALL=C sort -u <<< "$names")" ] || problem "the names are not in alphabetical order, or one is there twice"
work=$(mktemp -d)
export KURZ_PACKAGE_LIST=$list
command -v cygpath > /dev/null && KURZ_PACKAGE_LIST=$(cygpath -m "$list")

# As they are in the last commit here: each can be installed from its folder, and its example can be built
here=$PWD
command -v cygpath > /dev/null && here=$(cygpath -m "$PWD")
for folder in */; do
    name=${folder%/}
    grep -q "^$name " <<< "$(tr -d '\r' < "$list")" || problem "$name: it is not in list.txt"
    mkdir "$work/own-$name" && cd "$work/own-$name" || exit 1
    # it brings the packages that its own packages.txt names, and no others
    needed=$( (echo "$name"; [ ! -f "$here/$name/packages.txt" ] || grep -v '^#' "$here/$name/packages.txt" | awk 'NF { print $1 }') | LC_ALL=C sort)
    if kurz install "$here//$name" && [ "$(ls packages | LC_ALL=C sort)" = "$needed" ]; then
        kurz test "packages/$name/$name.kurz" || problem "$name: its tests"
        for file in "packages/$name"/*.kurz; do
            [ "$file" = "packages/$name/$name.kurz" ] && continue
            kurz build "$file" || problem "$name: $file cannot be built"
            ! grep -q '^test "' "$file" || kurz test "$file" || problem "$name: the tests in $file"
        done
    else
        problem "$name: it cannot be installed from its folder"
    fi
    cd - > /dev/null || exit 1
done

while read -r name address about; do
    [[ $address == https://* ]] || { problem "$name: the address must start with https://"; continue; }
    [ -n "$about" ] || { problem "$name: say what it does"; continue; }
    grep -qF "| [$name](" README.md || problem "$name: add it to the table in README.md"
    mkdir "$work/$name" && cd "$work/$name" || exit 1
    # only the last line counts: the first package with a C file also downloads Clang, which says so
    printf 'use %s\nprint("works")\n' "$name" > try.kurz
    if kurz install "$name" && [ "$(kurz run try.kurz | tr -d '\r' | tail -n 1)" = works ]; then
        if grep -q '^test "' "packages/$name/$name.kurz"; then
            kurz test "packages/$name/$name.kurz" || problem "$name: its tests"
        else
            echo "note: $name has no tests"
        fi
    else
        problem "$name: it cannot be installed or used"
    fi
    cd - > /dev/null || exit 1
done < <(tr -d '\r' < "$list" | grep -v '^#' | grep .)
[ $failed = 0 ] && echo "Every package works"
exit $failed
