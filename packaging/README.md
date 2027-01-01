# Packages

`.github/workflows/release.yml` builds these files when a `pure-X.Y.Z` tag is
pushed, and attaches them to the release on GitHub. A push to a `release-*`
branch builds and tests the same files without publishing them.

| File | Built with |
|---|---|
| `pure-X.Y.Z.tar.gz` and its `.sha256sum` | `make dist` |
| `.rpm` for the current Fedora | `pure.spec` |
| `.deb` for Debian stable (LLVM from backports) | `../pure/debian` |
| `.apk` for the current Alpine | `APKBUILD` |
| `.pkg.tar.zst` for Arch | `PKGBUILD` |
| `pure-lang.rb` for Homebrew | `Formula/pure-lang.rb` |

`build.sh` builds one of the packages in a container of that distribution, runs
Pure's tests, installs the result and runs the installed program. The packages
are for x86-64. They aren't signed, and the formula isn't tested by the workflow.

The version is in `pure/configure.ac`, `pure.nix`, `pure/NEWS`,
`pure/debian/changelog`, and in each file here.
