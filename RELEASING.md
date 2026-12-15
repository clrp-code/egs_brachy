# Development and release process

egs_brachy is distributed through two repositories:

- `clrp-code/egs_brachy` (this one): the application, its geometry and
  source libraries, tests and Doxygen documentation.
- `clrp-code/EGSnrc_CLRP`: the CLRP version of EGSnrc. It contains this
  repository as a submodule at `HEN_HOUSE/user_codes/egs_brachy`, the
  `eb-setup.sh` installer, and the workflow that builds the release tarballs.

A release of egs_brachy is therefore made in both, in the order given below.

## Branches

| Branch | Purpose |
|---|---|
| `main` | The last release. Changes only at a release or for an urgent fix. |
| `develop` | Integration of work for the next release. |

Development work is done on a branch created from `develop` and proposed as a
pull request against `develop`. It is merged once the test suite passes (`make test` in `$EGS_HOME/egs_brachy`) and the documentation
build of the pull request succeeds.

Both branches are protected: every change is a pull request (no approving
review is required), and neither can be force-pushed or deleted.

The documentation site is built from `main`, so it describes the last
release.

## Release names

Releases are named after the year, like those of EGSnrc: `v2026`, then
`v2026a`, `v2026b`, ... for updates during the year. The letters are CLRP's
own and do not follow NRC's. Pre-releases are `v2027-beta.1`, `v2027-beta.2`,
and so on.

The tag is `<name>` here (`v2027`) and `egs_brachy-<name>` in EGSnrc_CLRP
(`egs_brachy-v2027`).

## Making a release

Before starting:

- [ ] Every pull request meant for the release is merged into `develop`, in
      both repositories.
- [ ] The test suite passes on Linux and on macOS, from a fresh install of
      the EGSnrc_CLRP integration branch with the submodule on the tip of
      `develop`.
- [ ] The release notes are written. They list changes since the previous
      release, not since the betas.
- [ ] The user manual (`clrp-code/egs_brachy_manual`) is up to date.
- [ ] `CONTRIBUTORS` is up to date.

Optional beta: tag the tip of `develop` (`v2027-beta.1`), then follow
"In EGSnrc_CLRP" below on its integration branch instead of its release
branch. The tarball workflow creates a draft pre-release for tags containing
`alpha` or `beta`; publish it by hand. A published pre-release is offered to
users by `eb-setup.sh update`.

In this repository:

1. Open a pull request from `develop` into `main`, titled "Release v2027".
   Merge it with "Create a merge commit". Do not squash or rebase.
2. Create the GitHub release: tag `v2027`, target `main`, body from the
   release notes, no files attached.
3. Bring `develop` level with `main`:
   `git switch develop && git merge --ff-only origin/main && git push`.
   This push needs an administrator: the protection of `develop` lets
   administrators push, and a pull request cannot fast-forward.

In EGSnrc_CLRP: continue with the "Making a release" section of its
`RELEASING.md`.

Afterwards:

- [ ] Check that the documentation site was rebuilt from `main`.
- [ ] Publish the manual.
- [ ] Announce the release.

## Fixes between releases

For a problem that cannot wait for the next yearly release:

1. Create a branch from `main`, fix, open a pull request against `main`.
2. After the merge, release as above from step 2, with the next letter
   (`v2026a`).
3. Merge `main` into `develop` so the fix is not lost at the next release.

A fix that can wait goes to `develop` like any other change.

## v2026

The `develop` branch was created before v2026 was tagged, and work for the
next release was already merged into it. v2026 is therefore not released
from `develop`: it is tagged directly on `main`, which received only v2026
fixes, and `main` is then merged into `develop`. The procedure above applies
from the release after v2026.
