# Changelog (this fork)

Changes of this fork's releases, newest first. The root manager shows this file when it offers an
update. Releases before this file existed are listed with their build notes on the fork's Forgejo
releases page.

## 2026-12-10

- On a MediaProvider without its package-owned path check, the module counts that check as covered
  by its case-insensitive compare hook again, instead of retrying a hook that cannot be installed
  and reporting the core hooks incomplete.
- Unused strcasecmp hook code removed.
- Release pipeline: version codes stay above upstream's last release (v239), and the check of the
  build user's output no longer names a file the build never writes.
- The update dialog of the root manager shows this changelog instead of the whole README.
- README: the release zip is itself the signed FuseHide app; flashing it installs the app, also for
  LSPosed mode, where the Zygisk module disables itself when it finds the LSPosed scope at boot
  (otherwise disable it in the root manager).
- README: how to run the fork's tests.

## 2026-12-09

- These changes left the module itself as released in 1.370-ci9 (versionCode 370).
- Release pipeline: a release stops when upstream `main` has commits that this fork's `main` does
  not have yet; upstream changes are merged and reviewed in `main` first.
- Release pipeline: the build uses a Gradle home of its own job, and the release token is kept out
  of the environment of every program the release step starts.
