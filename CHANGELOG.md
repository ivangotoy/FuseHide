# Changelog (this fork)

Changes of this fork's releases, newest first. The root manager shows this file when it offers an
update. Releases before this file existed are listed with their build notes on the fork's Forgejo
releases page.

Each release has one section, headed "## <date> after <version>", where the version is the one in
`.forgejo/update.json` when the section is started (the release that is live then). Changes go into
that section until the next release; the release copies it into its release notes.

## 2027-01-01 after 1.421-ci15

- Merged upstream: listing a folder now also tells the module the folder's own path when the kernel
  serves the listing itself (FUSE-BPF). Before, a later lookup in that folder could miss a hide rule.
- Merged upstream: the session hook is also installed on a MediaProvider that imports
  `fuse_session_new_versioned`.
- Merged upstream: hooks that are installed from MediaProvider's library file no longer read freed
  memory while they are set up.
- Merged upstream: newer uihelper and UI libraries, steadier blur when switching tabs, and a smaller
  download (the app's code is stored compressed).
- Security: on an SD card or USB drive a hidden name is also hidden when it is asked for with dots at its
  end (`private.`). The card opens the same folder under both names, so its content could be read.
- Release pipeline: version codes stay above upstream's last release (now v250).
- The installer stops when a file could not be unpacked whole (storage full, read error). Before, it could
  report a damaged module as installed.
- A MediaProvider restart that the app gave up on no longer happens later on.
- Release pipeline: code that runs during the build can no longer reach the step that publishes.

## 2026-12-19 after 1.416-ci13

- Built with Android NDK r30 (30.0.16248370).
- Merged upstream: newer uihelper, build tools and libraries; local debug APKs are smaller.

## 2026-12-16 after 1.408-ci12

- Probe tab: Create, Mkdir, Rmdir, Unlink and Rename hand a path with a character above U+FFFF
  (emoji and the like) to the file system in standard UTF-8. Before, such a character reached it in
  JNI's modified UTF-8 (two 3-byte halves), so Create and Mkdir made an entry with a different name
  and the others answered "not found" for the real entry.

## 2026-12-15 after 1.404-ci11

- Storage root listings: a root that changed in the last two seconds is listed again instead of
  served from the cached listing. File times move in coarse steps (two seconds on FAT), so an entry
  created or removed right after the listing could leave them unchanged and the old listing served.
- Source comments: the rule for withholding an emptied readdirplus page stands above the function
  it describes again, not above the one before it.

## 2026-12-14 after 1.395-ci10

- Merged upstream: the FuseHide app can restart MediaProvider from its top bar, and the module's
  Action button in the root manager now opens the app instead of restarting MediaProvider itself.
- README: the module's Action button opens the app; MediaProvider is restarted from the app's top
  bar.
- MediaProvider honours a restart request only from the FuseHide app it trusts (the app whose
  signing certificate it pinned); another app under FuseHide's name gets no answer and restarts
  nothing.
- The app sends its MediaProvider restart request only to a system package under MediaProvider's
  names, never to an app installed under the name the device's MediaProvider does not use.
- Release pipeline: version codes stay above upstream's last release (now v242).
- Merged upstream: diagnostics of directory listings (timings, counts, the reply pages). In this
  fork they are written only while detailed debug logging is on; a missing original listing
  callback is still logged as an error.

## 2026-12-10 after 1.370-ci9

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

## 2026-12-09 after 1.370-ci9

- These changes left the module itself as released in 1.370-ci9 (versionCode 370).
- Release pipeline: a release stops when upstream `main` has commits that this fork's `main` does
  not have yet; upstream changes are merged and reviewed in `main` first.
- Release pipeline: the build uses a Gradle home of its own job, and the release token is kept out
  of the environment of every program the release step starts.
