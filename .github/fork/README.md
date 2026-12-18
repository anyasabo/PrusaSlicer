# Fork anyasabo/PrusaSlicer: branches and releases

## Branches

| Branch | What | Rules |
| --- | --- | --- |
| `master` | Follows `prusa3d/PrusaSlicer` master | Never push to it |
| `sequential-print` (and other topic branches) | One upstream pull request each, on the upstream base of `anya/main` (now `version_3.0.0-beta1`) | No fork files (no `.github/fork`, no `version.inc` change). A rebase onto a new upstream base needs a force-push with `--force-with-lease`. The old head gets a tag `archive/<old base>/<branch>` first |
| `anya/main` | The build that people use: the upstream base + a merge of each topic branch + the fork files | Merge, do not rebase. Commits of their own are the fork files, merge fixes and the `Fork:` commits that keep a topic branch working (see `git log --first-parent`) |

To update `anya/main`: merge the new upstream base (or a new upstream release tag), then merge each topic branch
again. A topic branch that upstream accepted is not merged again.

## Build

The same scripts run locally and in CI (`.github/workflows/fork-build.yml`):

```sh
.github/fork/build.sh all          # doc/Build.md step 1 and 2, install into build/dist
.github/fork/package-linux.sh      # or package-macos.sh: packages into build/package
```

With prebuilt dependencies: `DEPS_PREFIX="/path/a;/path/b" .github/fork/build.sh app`.

CI starts on each push to `anya/main` that changes more than documentation (`*.md`, `doc/`). It builds with clang:
Apple clang on macOS, and the latest LLVM (clang-23, lld) on Linux. A second compile with GCC 16 is a check for
warnings. It runs only by hand:

```sh
gh workflow run "Fork build" -R anyasabo/PrusaSlicer --ref anya/main -f gcc_check=true
```

Renovate (`renovate.json`) updates the GitHub Actions on `anya/main` only. It does not change `deps/`: a dependency
update goes to a topic branch for upstream. Renovate reads `renovate.json` only from the default branch of the
repository. If `anya/main` is the default branch of the fork, Renovate works. That is not set yet: Anya decides. The same
setting lets `gh workflow run` start a workflow that is not on `master`. Then also install the Renovate GitHub app.

## Release

1. Tag `anya/main`: `git tag -a v3.0.0-beta1-anya.1 -m "..."`, then push the tag.
2. CI builds macOS arm64 and Linux x86_64 and uploads them to the release of the tag (a pre-release).
3. A local build can also upload: `.github/fork/upload-release.sh v3.0.0-beta1-anya.1` (it uses `gh`).

The version is upstream `SLIC3R_VERSION`, with the suffix after `+` in the build ID (see `version.inc`). The suffix
comes from the tag: `anya.1`. A build without a tag gets `anya-dev.<commit>`. The build ID is in a generated
`BuildId.cpp` (topic branch `version-header`), so a new commit recompiles only that file.
