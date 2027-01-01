#!/usr/bin/env bash
# KernelSU module release pipeline. This repo keeps its own copy: it is not kept in sync with other module repos.
#
#   module-ci.sh build <workdir>    no forge token: stop if upstream has commits main lacks,
#                                   build the zip (the build runs as an unprivileged user)
#   module-ci.sh release <workdir>  forge token: check version + updateJson in the zip,
#                                   draft -> upload -> download back and verify ->
#                                   publish -> commit update.json
# The module zip of this repo is also a v2-signed APK (the installer pm-installs the zip itself), so
# the release step never rewrites it: build() writes version (-ci<run>) and updateJson into
# module.prop, the build step signs the zip, and the release step only checks them and publishes the
# bytes as signed. The build user signs with a throwaway key only; root replaces that signature with
# the fork key after the build user's processes are gone, and the signing secrets never reach it.
# The release step runs this script and the config as fetched from the dispatched
# commit, never the copies in the build workspace. A failure before publish
# deletes the draft once the forge confirms it is still one (a lost reply to the
# draft request is logged instead). Upstream is never merged here: a release builds exactly the
# dispatched commit, and upstream commits that commit lacks stop the build until they are merged
# and reviewed in main.
#
# Per-repo settings: .forgejo/module-ci.conf (sourced shell)
#   UPSTREAM_URL, UPSTREAM_BRANCH   upstream that must already be merged into main ("" = none)
#   ZIP_PREFIX                      release zip name prefix
#   VERSION_CODE_FLOOR              lowest versionCode allowed to release
#   VERSION_CODE_OFFSET             added to the built versionCode (default 0)
#   UPDATE_JSON_PATH                update.json path in main (default .forgejo/update.json)
#   SYNC_ROOT_PROP                  fork-owned module.prop in main kept at the released version
#   CHANGELOG_PATH                  changelog file in the tree ("" = none); its section headed
#                                   "... after <last released version>" goes into the release body
#   SIGN_CERT_SHA256                build step: SHA-256 of the certificate the signed zip must carry
#   APKSIGNER_JAR, APKSIGNER_JAR_SHA256  build step: the apksigner.jar root signs with, and its sha256
#   build()                         runs in the tree, leaves the module zip at "$OUT/module.zip"
#   prebuilt()                      instead of the upstream check + build: puts an upstream release zip at
#                                   "$OUT/module.zip" and a one-line source note in "$OUT/upstream-desc"
#   release_files()                 optional, release step: writes extra fork-only files for the
#                                   update.json commit (in-app update feeds) and lists them in
#                                   RELEASE_FILES; sees VERSION VC TAG ZIP_NAME ZIP_URL ZIP_SHA ZIP_SIZE
#                                   BUILT_VERSION SRC_SHA BODY CHANGELOG_URL UPDATE_URL; runs again on
#                                   each push attempt, on a fresh checkout of main
set -euo pipefail
# git has no timeout of its own: a fetch/clone/push whose server stops sending fails after
# 60 s below 1 KiB/s instead of holding the runner until the job timeout (values set by the
# caller are kept)
export GIT_HTTP_LOW_SPEED_LIMIT="${GIT_HTTP_LOW_SPEED_LIMIT:-1024}" GIT_HTTP_LOW_SPEED_TIME="${GIT_HTTP_LOW_SPEED_TIME:-60}"

# bash hands environment entries whose names are no shell identifier (X-TOKEN=...) to every child
# and cannot unset them: release mode starts once more with those entries removed (names only, never
# values, in argv); MCI_ENV_CLEAN stops a second round
if [ "${1:-}" = release ] && [ -z "${MCI_ENV_CLEAN:-}" ]; then
    MCI_UNSET=()
    while IFS= read -r -d '' e; do
        [[ "${e%%=*}" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]] || MCI_UNSET+=("--unset=${e%%=*}")
    done < "/proc/$$/environ"
    [ "${#MCI_UNSET[@]}" -eq 0 ] || exec env "${MCI_UNSET[@]}" MCI_ENV_CLEAN=1 "$BASH" "$0" "$@"
fi
MODE="${1:?mode}"; WORK="$(cd "${2:?workdir}" && pwd)"
: "${SERVER_URL:?}" "${REPOSITORY:?}" "${BASE_SHA:?}"
BUILD_UID=1000
OUT="$WORK/.ci-out"
export GIT_AUTHOR_NAME="Ivan Angelov" GIT_AUTHOR_EMAIL="ivangotoy@gmail.com"
export GIT_COMMITTER_NAME="$GIT_AUTHOR_NAME" GIT_COMMITTER_EMAIL="$GIT_AUTHOR_EMAIL"

log() { printf '==> %s\n' "$*" >&2; }
die() { printf 'ERROR: %s\n' "$*" >&2; exit 1; }
# first value of a key; the reader takes all its input (head -n1 would leave sed to die of SIGPIPE
# under pipefail on a key with many lines: status 141, no error line)
prop_get() { sed -n "s/^$1=//p" "$2" | sed -n 1p | tr -d '\r'; }
sha() { sha256sum "$1" | cut -d' ' -f1; }
sedq() { printf '%s' "$1" | sed 's/[\\|&]/\\&/g'; }  # text for the replacement of a s|...|...| command
jget() { python3 -I -c 'import json,sys;d=json.load(sys.stdin)
for k in sys.argv[1].split("."): d=d[int(k)] if k.isdigit() else d[k]
print(d)' "$1"; }
pack_paths() { (cd "$WORK" && zip -qr9 -X "$OUT/module.zip" "$@" -x '*/.gitkeep'); }
# Tasks of real uid $1 that still run, one /proc/<pid>/task/<tid> per line. Per task, from its status
# file (a /proc dir of a non-dumpable process reads as root's): zombies are skipped, as a killed
# orphan stays a zombie of that uid when the container's PID 1 does not reap it.
live_tasks_of() {
    local s k v uid state
    for s in /proc/[0-9]*/task/[0-9]*/status; do
        uid="" state=""
        while read -r k v _; do
            case "$k" in Uid:) uid="$v" ;; State:) state="$v" ;; esac
        done 2>/dev/null < "$s" || continue
        [ "$uid" = "$1" ] && [ "$state" != Z ] && printf '%s\n' "${s%/status}"
    done
    return 0
}
load_conf() {
    UPSTREAM_URL="" UPSTREAM_BRANCH="" ZIP_PREFIX="${REPOSITORY#*/}" VERSION_CODE_FLOOR=0 VERSION_CODE_OFFSET=0
    UPDATE_JSON_PATH=".forgejo/update.json" SYNC_ROOT_PROP="" CHANGELOG_PATH="" APKSIGNER_JAR="" APKSIGNER_JAR_SHA256=""
    # the hooks come from the conf only, never from functions the caller exported
    unset -f build prebuilt release_files
    . "$1"
}

if [ "$MODE" = build-user ]; then
    # unprivileged part of the build step
    cd "$WORK"; load_conf .forgejo/module-ci.conf
    if declare -F prebuilt >/dev/null; then prebuilt; else build; fi
    exit 0
fi

if [ "$MODE" = build ]; then
    # The signing secrets stay in root's part of this step: from here on they are shell variables
    # exported to no child (the build user never gets them), and a build without them is refused.
    export -n SIGN_KEYSTORE_B64 SIGN_KEY_ALIAS SIGN_STORE_PASSWORD SIGN_KEY_PASSWORD
    for v in SIGN_KEYSTORE_B64 SIGN_KEY_ALIAS SIGN_STORE_PASSWORD SIGN_KEY_PASSWORD; do
        [ -n "${!v:-}" ] || die "$v is not set: refusing a build with a throwaway key (the app could never update)"
    done
    cd "$WORK"
    rm -rf "$OUT"; mkdir -p "$OUT"
    git checkout -q -B main "$BASE_SHA"
    # the config of the commit being built, not of whatever the caller had checked out
    load_conf .forgejo/module-ci.conf
    [[ "${SIGN_CERT_SHA256:-}" =~ ^[0-9a-f]{64}$ ]] || die "SIGN_CERT_SHA256 is not a SHA-256 digest"
    [[ "$APKSIGNER_JAR" == /* && "$APKSIGNER_JAR_SHA256" =~ ^[0-9a-f]{64}$ ]] || die "APKSIGNER_JAR and APKSIGNER_JAR_SHA256 do not name the signer"
    [ -n "${JAVA_HOME_21:-}" ] && [ -x "$JAVA_HOME_21/bin/java" ] || die "JAVA_HOME_21 has no bin/java to run the signer"
    printf '.ci-out/\n.ci-home/\n' >> .git/info/exclude
    SRC_SHA="$BASE_SHA" UP_SHA="" DESC=""
    if ! declare -F prebuilt >/dev/null && [ -n "$UPSTREAM_URL" ]; then
        # upstream code is built and signed only after it was merged and reviewed in main
        log "checking $UPSTREAM_URL $UPSTREAM_BRANCH"
        git fetch -q "$UPSTREAM_URL" "$UPSTREAM_BRANCH"
        UP_SHA="$(git rev-parse FETCH_HEAD)"
        UP_NAME="${UPSTREAM_URL#https://github.com/}"; UP_NAME="${UP_NAME%.git}"
        git merge-base --is-ancestor "$UP_SHA" HEAD \
            || die "upstream has new commits ($UP_NAME $UPSTREAM_BRANCH ${UP_SHA:0:12}): merge and review them in main first"
        DESC="$UP_NAME@$UPSTREAM_BRANCH ${UP_SHA:0:12}"
    fi
    printf '%s\n%s\n' "$SRC_SHA" "$UP_SHA" > "$OUT/src"
    mkdir -p "$WORK/.ci-home"
    chown -R "$BUILD_UID:$BUILD_UID" "$WORK" "$OUT"
    # The runner makes its command files with mode 0666 and gives the next step, which has the release
    # token, the variables and PATH entries they hold: they are closed to the build user, and after his
    # end must be what they were. FORGEJO_* names the same files (forgejo-runner 13.3.0,
    # act/runner/step.go).
    CMD_FILES=() CMD_STATE=""
    cmd_state() { stat -c '%n %d:%i %f %u:%g' -- "${CMD_FILES[@]}" && sha256sum -- "${CMD_FILES[@]}"; }
    for v in GITHUB_ENV GITHUB_PATH GITHUB_OUTPUT GITHUB_STATE GITHUB_STEP_SUMMARY; do
        f="${!v:-}"
        if [ -z "$f" ]; then
            case "$v:${GITHUB_ACTIONS:-}:${FORGEJO_ACTIONS:-}:" in
                GITHUB_ENV:*true:*|GITHUB_PATH:*true:*) die "the runner names no $v: its command files cannot be closed to the build user" ;;
            esac
            continue
        fi
        [ -f "$f" ] && [ ! -L "$f" ] && [ -O "$f" ] || die "$v: $f is not a regular file of this user"
        d="$(dirname -- "$f")"
        [ -O "$d" ] && [ $((0$(stat -L -c %a -- "$d") & 022)) = 0 ] || die "$v: others can write in the folder of $f"
        chmod 0600 -- "$f"
        CMD_FILES+=("$f")
    done
    [ "${#CMD_FILES[@]}" = 0 ] || CMD_STATE="$(cmd_state)"
    log "building $SRC_SHA as uid $BUILD_UID"
    build_rc=0
    # The build user gets exactly the variables below, never the signing secrets (root signs after
    # the kill, below): take the export off every other variable (not unset: the caller may export a
    # name this script uses, such as WORK, OUT or BUILD_UID), export these with the builtin, and let
    # env(1) drop by name whatever bash cannot un-export (names that are not identifiers, exported
    # functions). Gradle gets a fresh home in this job's workspace, never the runner's shared
    # /ci/gradle: other repos' builds write there, and Gradle runs init scripts, properties, wrapper
    # distributions and cached jars from its home without checking them.
    (   keep=" PATH JAVA_HOME JAVA_HOME_21 JAVA_HOME_26 SERVER_URL REPOSITORY BASE_SHA RUN_NUMBER GIT_HTTP_LOW_SPEED_LIMIT GIT_HTTP_LOW_SPEED_TIME "
        drop=()
        for v in $(compgen -e); do
            case "$keep" in *" $v "*) ;; *) export -n "$v" 2>/dev/null || drop+=(-u "$v") ;; esac
        done
        while IFS= read -r -d '' e; do
            [[ "${e%%=*}" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]] || drop+=(-u "${e%%=*}")
        done < "/proc/$BASHPID/environ"
        export PATH GIT_HTTP_LOW_SPEED_LIMIT GIT_HTTP_LOW_SPEED_TIME HOME="$WORK/.ci-home" LANG=C.UTF-8 GRADLE_USER_HOME="$WORK/.ci-home/gradle" \
            JAVA_HOME="${JAVA_HOME:-}" JAVA_HOME_21="${JAVA_HOME_21:-}" JAVA_HOME_26="${JAVA_HOME_26:-}" \
            ANDROID_HOME=/opt/android-sdk ANDROID_SDK_ROOT=/opt/android-sdk \
            SERVER_URL="$SERVER_URL" REPOSITORY="$REPOSITORY" BASE_SHA="$BASE_SHA" RUN_NUMBER="${RUN_NUMBER:-}" OUT="$OUT"
        exec env ${drop[@]+"${drop[@]}"} setpriv --reuid="$BUILD_UID" --regid="$BUILD_UID" --clear-groups \
            bash "$WORK/.forgejo/module-ci.sh" build-user "$WORK"
    ) || build_rc=$?
    # nothing the build user started outlives the build, whether it failed or not. The kill can
    # fail (setpriv cannot start under a process limit) and returns before its targets are gone:
    # repeat it until no task of the build user runs, and stop here if one still does. `--` ends
    # kill's options: procps kill reads a bare -1 after the signal as an option and kills nothing.
    # The kill runs as the build user, whose code can read its environment (it gets none: this step's
    # holds the forge's automatic token) and can end it first. A kill that did not run to its end (126,
    # 127 or a signal) does not count: one look at /proc can miss a process that forks all the time.
    kill_tries=0
    while :; do
        kill_rc=0
        kill_err="$(env -i PATH="$PATH" setpriv --reuid="$BUILD_UID" --regid="$BUILD_UID" --clear-groups kill -9 -- -1 2>&1)" || kill_rc=$?
        [ "$kill_rc" -ge 126 ] || [ -n "$(live_tasks_of "$BUILD_UID")" ] || break
        kill_tries=$((kill_tries + 1))
        [ "$kill_tries" -lt 25 ] || die "processes of uid $BUILD_UID survived the kill (exit $kill_rc): $(live_tasks_of "$BUILD_UID" | head -n5 | tr '\n' ' ')${kill_err:+(kill: ${kill_err:0:200})}"
        sleep 0.2
    done
    [ "$build_rc" = 0 ] || die "build failed"
    [ -z "$CMD_STATE" ] || [ "$(cmd_state 2>&1)" = "$CMD_STATE" ] || die "the runner's command files were changed during the build"
    # OUT belonged to the build user until the kill above: a link left in it (symbolic, or a hard
    # link: a second name of a file elsewhere) would turn the read and the write below, or the
    # release step's reads, into root's read or write of any file. Only a real directory and, for
    # each name, nothing or a regular file with a single link are used.
    [ -d "$OUT" ] && [ ! -L "$OUT" ] || die "$OUT is not a directory"
    for f in module.zip upstream-desc desc src; do
        [ ! -L "$OUT/$f" ] && { [ ! -e "$OUT/$f" ] || { [ -f "$OUT/$f" ] && [ "$(stat -c %h -- "$OUT/$f")" = 1 ]; }; } \
            || die "$OUT/$f is not a regular file with a single link"
    done
    [ -f "$OUT/module.zip" ] || die "build left no $OUT/module.zip"
    [ -f "$OUT/upstream-desc" ] && DESC="$(head -n1 "$OUT/upstream-desc")"
    printf '%s\n' "$DESC" > "$OUT/desc"
    # the source record the release step publishes from is root's, not what the build user left in OUT
    printf '%s\n%s\n' "$SRC_SHA" "$UP_SHA" > "$OUT/src"
    # Signing, the last change to the zip bytes. The zip leaves OUT first, so a failure from here on
    # leaves nothing to publish. The signer is the pinned apksigner.jar, copied into a root-only
    # directory and run there by the image's JDK: the SDK is a runner directory shared with other
    # jobs and written outside this job, so neither its apksigner wrapper (java from PATH, a library
    # path in the SDK) nor the jar in place is trusted. The key is decoded into that directory only
    # and the passwords reach the signer only as its environment (env: forms), never argv. apksigner
    # drops the throwaway signature.
    SIGN_DIR="$(mktemp -d)"
    trap 'rm -rf "$SIGN_DIR"' EXIT
    cp -- "$OUT/module.zip" "$SIGN_DIR/built.zip"
    rm -f -- "$OUT/module.zip"
    cp -- "$APKSIGNER_JAR" "$SIGN_DIR/apksigner.jar"
    [ "$(sha "$SIGN_DIR/apksigner.jar")" = "$APKSIGNER_JAR_SHA256" ] || die "$APKSIGNER_JAR is not the pinned apksigner.jar"
    (umask 077; printf '%s' "$SIGN_KEYSTORE_B64" | base64 -d > "$SIGN_DIR/fork.p12") || die "SIGN_KEYSTORE_B64 is not base64"
    (cd "$SIGN_DIR" && SIGN_STORE_PASSWORD="$SIGN_STORE_PASSWORD" SIGN_KEY_PASSWORD="$SIGN_KEY_PASSWORD" \
        "$JAVA_HOME_21/bin/java" -Djava.io.tmpdir="$SIGN_DIR" -jar "$SIGN_DIR/apksigner.jar" sign \
        --v1-signing-enabled false --v2-signing-enabled true --v3-signing-enabled false --v4-signing-enabled false \
        --min-sdk-version 31 --ks "$SIGN_DIR/fork.p12" --ks-type PKCS12 --ks-key-alias "$SIGN_KEY_ALIAS" \
        --ks-pass env:SIGN_STORE_PASSWORD --key-pass env:SIGN_KEY_PASSWORD --out "$SIGN_DIR/module.zip" "$SIGN_DIR/built.zip") >&2 \
        || die "signing failed"
    rm -f -- "$SIGN_DIR/fork.p12"
    (cd "$SIGN_DIR" && "$JAVA_HOME_21/bin/java" -Djava.io.tmpdir="$SIGN_DIR" -jar "$SIGN_DIR/apksigner.jar" verify \
        --min-sdk-version 31 --print-certs --verbose "$SIGN_DIR/module.zip") > "$SIGN_DIR/verify" 2>&1 \
        || { cat "$SIGN_DIR/verify" >&2; die "the signed zip does not verify"; }
    grep -qx 'Verifies' "$SIGN_DIR/verify" && grep -qx 'Number of signers: 1' "$SIGN_DIR/verify" \
        && [ "$(grep -E '^Verified using .*: true$' "$SIGN_DIR/verify")" = 'Verified using v2 scheme (APK Signature Scheme v2): true' ] \
        || { cat "$SIGN_DIR/verify" >&2; die "the signed zip is not v2-only with one signer"; }
    CERT="$(sed -n 's/^.*[Ss]igner.*: certificate SHA-256 digest: \([0-9a-f]\{64\}\)$/\1/p' "$SIGN_DIR/verify" | sort -u)"
    [ "$CERT" = "$SIGN_CERT_SHA256" ] || die "the signer certificate ${CERT:-(none)} is not SIGN_CERT_SHA256 $SIGN_CERT_SHA256: nothing is published"
    mv -- "$SIGN_DIR/module.zip" "$OUT/module.zip"
    log "module.zip signed, certificate SHA-256 $CERT, zip sha256 $(sha "$OUT/module.zip")"
    log "build done"
    exit 0
fi

[ "$MODE" = release ] || die "unknown mode $MODE"
: "${RELEASE_TOKEN:?}" "${RUN_NUMBER:?}"
# the token stays a shell variable: no child process (curl, git, python3, unzip) gets it in its
# environment
# nor does the forge's automatic token (FORGEJO_TOKEN, GITHUB_TOKEN, in every step's environment),
# which is not used here at all: every *TOKEN* variable loses its export
for v in $(compgen -e); do case "$v" in *TOKEN*) export -n "$v" ;; esac; done
API="$SERVER_URL/api/v1/repos/$REPOSITORY"
# The token never goes into argv: curl reads the header from a 0600 file that is removed
# on exit, git gets it through GIT_CONFIG_* environment variables
AUTH_DIR="$(mktemp -d)"
trap 'rm -rf "$AUTH_DIR"' EXIT
AUTH_H="$AUTH_DIR/header"
(umask 077; printf 'Authorization: token %s\n' "$RELEASE_TOKEN" > "$AUTH_H")
auth() { printf 'Authorization: token %s' "$RELEASE_TOKEN"; }
# Only reads are retried: a retried POST/PATCH/DELETE can repeat a change the forge made
api() {
    local m="$1" p="$2" r=""; shift 2
    case "$m" in GET|HEAD) r="--retry 3" ;; esac
    curl -sS --connect-timeout 30 --max-time 600 --fail-with-body $r -X "$m" -H "@$AUTH_H" "$@" "$API$p"
}
http_code() { curl -sS --connect-timeout 30 --max-time 600 -o /dev/null -w '%{http_code}' -H "@$AUTH_H" "$API$1"; }
git_auth() {
    (n="${GIT_CONFIG_COUNT:-0}"
     export GIT_CONFIG_COUNT=$((n + 1)) "GIT_CONFIG_KEY_$n=http.extraHeader" "GIT_CONFIG_VALUE_$n=$(auth)"
     git "$@")
}

# release values the build had to write into module.prop (release mode never rewrites the zip)
check_built_prop() {
    [ "$(prop_get version "$1")" = "$VERSION" ] || die "built version '$(prop_get version "$1")' is not $VERSION"
    [ "$(prop_get versionCode "$1")" = "$VC" ] || die "built versionCode '$(prop_get versionCode "$1")' is not $VC"
    [ "$(prop_get updateJson "$1")" = "$UPDATE_URL" ] || die "built updateJson '$(prop_get updateJson "$1")' is not $UPDATE_URL"
}
# highest versionCode already offered: update.json at main's tip (run in the release clone) and every
# published release body ("versionCode N" line); 0 when there is neither
last_published_vc() {
    local u=0 r
    if [ -f "$UPDATE_JSON_PATH" ]; then
        u="$(jget versionCode < "$UPDATE_JSON_PATH")" || die "$UPDATE_JSON_PATH is unreadable"
    fi
    [[ "$u" =~ ^[0-9]+$ ]] || die "$UPDATE_JSON_PATH versionCode '$u' is not a number"
    r="$(api GET "/releases?draft=false&limit=50" | python3 -I -c 'import json, re, sys
best = 0
for x in json.load(sys.stdin):
    if x.get("draft"):
        continue
    for m in re.finditer(r"^versionCode ([0-9]+)$", re.split(r"\r?\n[ \t]*\r?\n", x.get("body") or "", maxsplit=1)[0], re.M):
        best = max(best, int(m.group(1)))
print(best)')" || die "release list unreadable"
    echo $((u > r ? u : r))
}

REL="$(pwd)/rel"
rm -rf "$REL"; mkdir -p "$REL"
git_auth clone -q --branch main "$SERVER_URL/$REPOSITORY.git" "$REL/repo"
cd "$REL/repo"
git cat-file -e "$BASE_SHA^{commit}" && git merge-base --is-ancestor "$BASE_SHA" HEAD || die "base $BASE_SHA not in main"
git show "$BASE_SHA:.forgejo/module-ci.conf" > "$REL/module-ci.conf"
load_conf "$REL/module-ci.conf"

# build results are data owned by the build user: regular files only, checked before use
regular() { [ -f "$1" ] && [ ! -L "$1" ] || die "$1 is not a regular file"; }
regular "$OUT/src"; regular "$OUT/desc"; regular "$OUT/module.zip"
# a file that ends early is judged by the checks below (read returns 1 at its end, a silent exit here)
{ read -r SRC_SHA || :; read -r UP_SHA || :; } < "$OUT/src"
# sed reads to the end: a reader that exits after the first line (head -n1) can kill the writer with
# SIGPIPE, and pipefail would stop the release on it
DESC="$(head -c 200 "$OUT/desc" | sed -n 1p | tr -cd '[:print:]')"
[[ "$SRC_SHA" =~ ^[0-9a-f]{40}$ ]] || die "bad source sha"
# the build step builds the dispatched commit only (it never merges)
[ "$SRC_SHA" = "$BASE_SHA" ] || die "built $SRC_SHA is not the dispatched $BASE_SHA"
cp "$OUT/module.zip" "$REL/module.zip"

# version and updateJson inside the zip
unzip -p "$REL/module.zip" module.prop > "$REL/built.prop" || die "zip has no module.prop at its root"
BUILT_VERSION="$(prop_get version "$REL/built.prop")"
BUILT_VC="$(prop_get versionCode "$REL/built.prop")"
case "$BUILT_VC" in ''|*[!0-9]*) die "built versionCode '$BUILT_VC' is not a number" ;; esac
VERSION="$(printf '%s' "$BUILT_VERSION" | sed -E 's/-(fork|ci)[0-9]+$//')-ci$RUN_NUMBER"
VC=$((BUILT_VC + VERSION_CODE_OFFSET))
[ "$VC" -ge "$VERSION_CODE_FLOOR" ] || die "versionCode $VC is below the floor $VERSION_CODE_FLOOR"
TAG="$(printf '%s' "$VERSION" | sed -E 's/[^A-Za-z0-9._-]+/-/g; s/-+/-/g; s/^-//; s/-$//')"
case "$TAG" in v*) ;; *) TAG="v$TAG" ;; esac
ZIP_NAME="$ZIP_PREFIX-$TAG.zip"
UPDATE_URL="$SERVER_URL/$REPOSITORY/raw/branch/main/$UPDATE_JSON_PATH"
ZIP_URL="$SERVER_URL/$REPOSITORY/releases/download/$TAG/$ZIP_NAME"
CHANGELOG_URL=""
if [ -n "$CHANGELOG_PATH" ]; then
    # an empty changelog makes the manager refuse the update
    git cat-file -e "$SRC_SHA:$CHANGELOG_PATH" 2>/dev/null || die "changelog $CHANGELOG_PATH is not in $SRC_SHA"
    CHANGELOG_URL="$SERVER_URL/$REPOSITORY/raw/commit/$SRC_SHA/$CHANGELOG_PATH"
fi
log "version $VERSION versionCode $VC tag $TAG"
# a signed zip cannot be renumbered here: a versionCode the updater already offered is refused
LAST_VC="$(last_published_vc)"
[ "$VC" -gt "$LAST_VC" ] || die "versionCode $VC is not above the last published $LAST_VC: push a new commit, then dispatch"

# the zip is a signed APK: any rewrite breaks its signature, so the built module.prop must already
# hold the release values (build() writes them before signing)
check_built_prop "$REL/built.prop"
cp "$REL/module.zip" "$REL/$ZIP_NAME"
ZIP="$REL/$ZIP_NAME"
unzip -tq "$ZIP" >/dev/null || die "zip test failed"
ZIP_SHA="$(sha "$ZIP")"
log "zip $ZIP_NAME sha256 $ZIP_SHA"

RELEASE_ID="" PUBLISHED=0 DRAFT_REQUESTED=0
cleanup() {
    rc=$?
    if [ "$rc" -ne 0 ] && [ -z "$RELEASE_ID" ] && [ "$DRAFT_REQUESTED" = 1 ]; then
        # a rejected request, or one the forge applied with its reply lost: no id to delete by
        log "failure: the draft request for $TAG failed or its reply was lost; the forge may hold that draft: check it by hand"
    fi
    if [ "$rc" -ne 0 ] && [ -n "$RELEASE_ID" ] && [ "$PUBLISHED" != 1 ]; then
        # a publish PATCH whose reply was lost may still have been applied: delete only a confirmed draft
        draft="$(api GET "/releases/$RELEASE_ID" | jget draft || true)"
        if [ "$draft" = True ]; then
            log "failure before publish: deleting draft release $RELEASE_ID"
            api DELETE "/releases/$RELEASE_ID" >/dev/null || true
        else
            log "failure: release $RELEASE_ID not deleted (draft state '${draft:-unreadable}'): check it by hand"
        fi
    fi
    rm -rf "$AUTH_DIR"
    exit "$rc"
}
trap cleanup EXIT

# draft release, upload, download back, verify
[ "$(http_code "/releases/tags/$TAG")" = 404 ] || die "release $TAG exists (or the check failed)"
[ "$(http_code "/tags/$TAG")" = 404 ] || die "tag $TAG exists (or the check failed)"
BODY="$(printf 'Built by module-release #%s from %s (%s).\nversionCode %s\nsha256 %s  %s\nupdateJson %s' \
    "$RUN_NUMBER" "${SRC_SHA:0:12}" "${DESC:-fork main}" "$VC" "$ZIP_SHA" "$ZIP_NAME" "$UPDATE_URL")"
# notes - the section of CHANGELOG_PATH at SRC_SHA headed "... after <V>", V the version
# main's UPDATE_JSON_PATH names (the last release), up to the next heading or "---", cut
# (at a whole character) where it would take more than 60000 characters JSON-escaped:
# the body goes to python3 and, escaped in the request, to curl as one argument each, and
# Linux refuses one over 128 KiB (a non-ASCII character is 6 escaped, 3 UTF-8 bytes);
# nothing when there is no such section or it cannot be read
notes() {
    local prev
    [ -n "$CHANGELOG_PATH" ] || return 0
    prev="$(git show "HEAD:$UPDATE_JSON_PATH" 2>/dev/null | python3 -I -c 'import json,sys
d=json.load(sys.stdin); v=d.get("version") if isinstance(d,dict) else None
print(v if isinstance(v,str) else "")')" || return 0
    [ -n "$prev" ] || return 0
    git show "$SRC_SHA:$CHANGELOG_PATH" 2>/dev/null | python3 -I -c 'import json,re,sys
want=re.compile(r"#{2,6} .* after "+re.escape(sys.argv[1])+r"[ \t]*")
out=None
for line in sys.stdin.read().splitlines():
    if out is None:
        if want.fullmatch(line): out=[line]
    elif re.match(r"#{1,6} |---[ \t]*$", line): break
    else: out.append(line)
if out:
    s="\n".join(out).strip(); n=0
    for i,c in enumerate(s):
        n+=len(json.dumps(c))-2
        if n>60000: s=s[:i]; break
    print(s)' "$prev"
}
# this release's changelog section after a blank line (the release list's versionCode lines are read
# only above it)
NOTES="$(notes)" || NOTES=""
[ -z "$NOTES" ] || BODY="$BODY"$'\n\n'"$NOTES"
REQ="$(python3 -I -c 'import json,sys;print(json.dumps({"tag_name":sys.argv[1],"target_commitish":"main","name":sys.argv[2],"body":sys.argv[3],"draft":True}))' "$TAG" "$ZIP_PREFIX $VERSION" "$BODY")"
DRAFT_REQUESTED=1
RELEASE_ID="$(api POST /releases -H 'Content-Type: application/json' -d "$REQ" | jget id)"
log "draft release $RELEASE_ID, uploading $ZIP_NAME"
ASSET_ID="$(api POST "/releases/$RELEASE_ID/assets?name=$ZIP_NAME" -F "attachment=@$ZIP" | jget id)"
ASSET_URL="$(api GET "/releases/$RELEASE_ID/assets/$ASSET_ID" | jget browser_download_url)"
log "downloading back $ASSET_URL"
curl -sSL --connect-timeout 30 --max-time 600 --fail-with-body -H "@$AUTH_H" -o "$REL/back.zip" "$ASSET_URL"
[ "$(sha "$REL/back.zip")" = "$ZIP_SHA" ] || die "downloaded asset sha256 differs"
unzip -tq "$REL/back.zip" >/dev/null || die "downloaded asset fails zip test"

# publish at the built commit
REQ="$(python3 -I -c 'import json,sys;print(json.dumps({"draft":False,"target_commitish":sys.argv[1]}))' "$SRC_SHA")"
api PATCH "/releases/$RELEASE_ID" -H 'Content-Type: application/json' -d "$REQ" >/dev/null
PUBLISHED=1
TAG_SHA="$(api GET "/tags/$TAG" | jget commit.sha)"
[ "$TAG_SHA" = "$SRC_SHA" ] || die "published tag $TAG points at $TAG_SHA, expected $SRC_SHA"
for i in 1 2 3 4 5; do curl -fsSL --connect-timeout 30 --max-time 600 -o "$REL/anon.zip" "$ZIP_URL" && break; sleep 5; done
[ "$(sha "$REL/anon.zip")" = "$ZIP_SHA" ] || die "anonymous download of $ZIP_URL differs"
log "published $TAG"

# update.json (and the fork-owned module.prop) in main. A commit that lands on main between the fetch
# and the push makes the push fail with the release already published: fetch, write, commit and push
# again on the new tip, at most PUSH_ATTEMPTS times
PUSH_ATTEMPTS=3
attempt=1
while :; do
    git_auth fetch -q origin main
    git checkout -q -B main FETCH_HEAD
    mkdir -p "$(dirname "$UPDATE_JSON_PATH")"
    python3 -I - "$UPDATE_JSON_PATH" "$VERSION" "$VC" "$ZIP_URL" "$CHANGELOG_URL" <<'PY'
import json, sys
path, version, vc, zip_url, changelog = sys.argv[1:]
with open(path, "w") as f:
    f.write(json.dumps({"version": version, "versionCode": int(vc), "zipUrl": zip_url, "changelog": changelog}, indent=2) + "\n")
PY
    git add -- "$UPDATE_JSON_PATH"
    if declare -F release_files >/dev/null; then
        RELEASE_FILES="" ZIP_SIZE="$(stat -c %s "$ZIP")"
        release_files
        for f in $RELEASE_FILES; do git add -- "$f"; done
    fi
    if [ -n "$SYNC_ROOT_PROP" ]; then
        sed -i -E "s|^version=.*|version=$(sedq "$VERSION")|; s|^versionCode=.*|versionCode=$VC|; s|^updateJson=.*|updateJson=$(sedq "$UPDATE_URL")|" "$SYNC_ROOT_PROP"
        git add -- "$SYNC_ROOT_PROP"
    fi
    # a push whose reply was lost can have landed: main then carries these files already
    if git diff --cached --quiet; then log "main already carries update.json $VERSION"; break; fi
    git commit -q -m "update.json: $VERSION (versionCode $VC)"
    git_auth push -q origin HEAD:refs/heads/main && break
    [ "$attempt" -lt "$PUSH_ATTEMPTS" ] || die "push of update.json failed after $PUSH_ATTEMPTS attempts (main kept moving)"
    log "push of update.json refused (attempt $attempt of $PUSH_ATTEMPTS): fetching main again"
    attempt=$((attempt + 1))
done
got=""
for i in 1 2 3 4 5; do
    got="$(curl -fsS --connect-timeout 30 --max-time 600 "$UPDATE_URL" | jget versionCode || true)"
    [ "$got" = "$VC" ] && break; sleep 5
done
[ "$got" = "$VC" ] || die "$UPDATE_URL answers versionCode '$got', expected $VC"
log "done: $UPDATE_URL -> $TAG"
