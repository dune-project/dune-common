#!/usr/bin/env bash
# SPDX-FileCopyrightInfo: Copyright © DUNE Project contributors, see file LICENSE.md in module root
# SPDX-License-Identifier: LicenseRef-GPL-2.0-only-with-DUNE-exception

# Test that dunecontrol reads opts files with Windows (CRLF) line endings in
# the same way as opts files with Unix (LF) line endings.
#
# Usage: check-crlf-opts.sh <path/to/dunecontrol>
#
# Two dummy modules dune-a and dune-b (depending on dune-a) are configured with
# a fake cmake command, set in the opts file, that records its arguments.

set -eu

DUNECONTROL="$1"
TMPDIR_ROOT="$(mktemp -d)"
trap 'rm -rf "$TMPDIR_ROOT"' EXIT

# run dunecontrol in a fresh directory with an opts file using the given line ending
# and print the arguments passed to the fake cmake of module dune-b
run_dunecontrol() {
  local eol="$1"
  local root="$TMPDIR_ROOT/$2"
  mkdir -p "$root/dune-a" "$root/dune-b"

  printf 'Module: dune-a\nVersion: 0.1\nMaintainer: test@dune-project.org\n' > "$root/dune-a/dune.module"
  printf 'Module: dune-b\nVersion: 0.1\nMaintainer: test@dune-project.org\nDepends: dune-a\n' > "$root/dune-b/dune.module"
  # dunecontrol treats only directories with a CMakeLists.txt as source modules
  touch "$root/dune-a/CMakeLists.txt" "$root/dune-b/CMakeLists.txt"

  # fake cmake: records its arguments and provides a config file for dependent modules
  cat > "$root/fake-cmake" <<'EOF'
#!/usr/bin/env bash
printf '%s\n' "$@" > cmake-args.txt
touch fake-config.cmake
EOF
  chmod +x "$root/fake-cmake"

  printf "CMAKE=\"$root/fake-cmake\"$eol" > "$root/test.opts"
  printf "CMAKE_FLAGS=\"\\\\$eol -DCMAKE_BUILD_TYPE=Release \\\\$eol -DUSE_FEATURE=ON \\\\$eol\"$eol" >> "$root/test.opts"
  printf "BUILDDIR=build-test$eol" >> "$root/test.opts"

  # Run dunecontrol in a clean environment: when the tests are run through
  # `dunecontrol bexec ctest` (as in the CI), the outer dunecontrol exports its
  # module list (FOUND_MODULES, PATH_<module>, ...), which the inner dunecontrol
  # would reuse instead of searching DUNE_CONTROL_PATH.
  (cd "$root" && env -i PATH="$PATH" HOME="${HOME:-/}" DUNE_CONTROL_PATH="$root" \
    "$DUNECONTROL" --opts="$root/test.opts" cmake) > "$root/dunecontrol.log" 2>&1 || {
    echo "ERROR: dunecontrol failed with $2 opts file:" >&2
    cat "$root/dunecontrol.log" >&2
    exit 1
  }

  local args="$root/dune-b/build-test/cmake-args.txt"
  if ! test -f "$args"; then
    echo "ERROR: fake cmake was not called in $root/dune-b/build-test with $2 opts file:" >&2
    ls -R "$root" >&2
    exit 1
  fi
  # make the output independent of the temporary directory
  sed -e "s|$root|ROOT|g" "$args"
}

unix_args="$(run_dunecontrol '\n' unix)"
crlf_args="$(run_dunecontrol '\r\n' crlf)"

status=0
for expected in "-Ddune-a_DIR=ROOT/dune-a/build-test" "-DCMAKE_BUILD_TYPE=Release" "-DUSE_FEATURE=ON" "ROOT/dune-b"; do
  if ! grep -qxF -e "$expected" <<< "$crlf_args"; then
    echo "ERROR: argument '$expected' not passed to cmake with CRLF opts file" >&2
    status=1
  fi
done

if [[ "$crlf_args" == *$'\r'* ]]; then
  echo "ERROR: carriage return passed to cmake with CRLF opts file" >&2
  status=1
fi

if [[ "$unix_args" != "$crlf_args" ]]; then
  echo "ERROR: cmake arguments differ between LF and CRLF opts files" >&2
  diff <(echo "$unix_args") <(echo "$crlf_args") | cat -A >&2 || true
  status=1
fi

if test $status -ne 0; then
  echo "cmake arguments with CRLF opts file:" >&2
  cat -A <<< "$crlf_args" >&2
fi
exit $status
