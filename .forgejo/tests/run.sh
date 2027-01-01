#!/usr/bin/env bash
# Offline tests for the fork's release config: bash .forgejo/tests/run.sh [repo-root]
# Made-up values only; needs bash, python3, git, zip and unzip; keytool and the
# checked-out uihelper submodule for the build cases.
# Not part of the module zip (the zip is the APK plus template/module).
set -u
ROOT="$(cd "${1:-$(dirname "$0")/../..}" && pwd)" || exit 2
CONF="$ROOT/.forgejo/module-ci.conf"
CI="$ROOT/.forgejo/module-ci.sh"
SCRATCH="$(mktemp -d)"
[ -n "${KEEP:-}" ] || trap 'rm -rf "$SCRATCH"' EXIT
PASS=0 FAIL=0 SKIP=0
ok() { PASS=$((PASS + 1)); echo "PASS $1"; }
no() { FAIL=$((FAIL + 1)); echo "FAIL $1"; }
skip() { SKIP=$((SKIP + 1)); echo "SKIP $1"; }
check() { local name="$1"; shift; if "$@"; then ok "$name"; else no "$name"; fi; }

PROP_TEXT='id=zygisk_fusehide
name=Zygisk - FuseHide
version=@VERSION_NAME@ (@VERSION_CODE@-@COMMIT_HASH@-@BUILD_TYPE@)
versionCode=@VERSION_CODE@
author=XiaoTong
description=Hide /sdcard paths per-UID in the MediaProvider FUSE daemon via Zygisk
updateJson=https://raw.githubusercontent.com/XiaoTong6666/FuseHide/pages/fusehide_zygisk.json'
PW="$(printf 'fixture-%s' 1)"

# fake workspace for build(): the gradlew stub records what the build sees and leaves a module zip
make_work() {
    W="$SCRATCH/$1"
    mkdir -p "$W/home" "$W/out" "$W/template/module" "$W/app/src/test/cpp"
    printf 'echo native-tests >> "$STUB_LOG"\n' > "$W/app/src/test/cpp/run.sh"
    printf '%s\n' "$PROP_TEXT" > "$W/template/module/module.prop"
    cp "$ROOT/app/build.gradle.kts" "$W/app/build.gradle.kts"
    mkdir -p "$W/uihelper/gradle/sfcompose-plugin"
    cp "$ROOT/uihelper/gradle/sfcompose-plugin/build.gradle.kts" "$W/uihelper/gradle/sfcompose-plugin/build.gradle.kts"
    cat > "$W/gradlew" <<'EOF'
#!/bin/sh
echo "gradlew $*" >> "$STUB_LOG"
[ -z "${STUB_FAIL:-}" ] || exit 1
stat -c '%a' local.properties "$HOME/sign" > "$STUB_LOG.perm"
cp local.properties "$STUB_LOG.props"
ks="$(sed -n 's/^ANDROID_DEBUG_KEYSTORE=//p' local.properties)"
if command -v keytool >/dev/null 2>&1; then
    keytool -list -keystore "$ks" -storepass android -alias androiddebugkey > "$STUB_LOG.ks" 2>&1 && echo opened >> "$STUB_LOG.ks"
fi
cp template/module/module.prop "$STUB_LOG.prop"
cp app/build.gradle.kts "$STUB_LOG.gradle"
cp uihelper/gradle/sfcompose-plugin/build.gradle.kts "$STUB_LOG.plugin"
mkdir -p app/build/zygisk
echo zip > app/build/zygisk/FuseHide-1.240_240-0123abc-release.zip
EOF
    chmod +x "$W/gradlew"
}

# runs build() as module-ci.sh build-user does: bash with set -euo pipefail that exits after build,
# with the build user's variables (never the signing secrets)
run_build() {
    (cd "$W" && env -i PATH=/usr/local/bin:/usr/bin:/bin HOME="$W/home" OUT="$W/out" STUB_LOG="$W/gradle.log" \
        STUB_FAIL="${STUB_FAIL:-}" JAVA_HOME_21="${JAVA_HOME:-/usr}" RUN_NUMBER="${T_RUN-7}" \
        SERVER_URL="${T_SERVER:-https://forge.example.invalid}" REPOSITORY=owner/FuseHide \
        bash -c 'set -euo pipefail; git() { printf "%s\\n" "$*" >> "$STUB_LOG.git"; }; . "$1"; build' _ "$CONF") > "$W/build.out" 2>&1
}

if command -v keytool >/dev/null 2>&1; then
    make_work ok; run_build; rc=$?
    check "build: exit 0" [ "$rc" = 0 ]
    check "build: module zip moved to OUT" [ -f "$W/out/module.zip" ]
    check "build: version line stamped with -ci<run> before signing" grep -qx 'version=@VERSION_NAME@-ci7' "$W/gradle.log.prop"
    check "build: versionCode line untouched" grep -qx 'versionCode=@VERSION_CODE@' "$W/gradle.log.prop"
    check "build: updateJson is the fork feed" \
        grep -qx 'updateJson=https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json' "$W/gradle.log.prop"
    check "build: one updateJson line" [ "$(grep -c '^updateJson=' "$W/gradle.log.prop")" = 1 ]
    check "build: other module.prop lines unchanged" sh -c 'grep -v "^version=\|^updateJson=" "$1" | cmp -s - "$2"' _ \
        "$W/gradle.log.prop" <(printf '%s\n' "$PROP_TEXT" | grep -v '^version=\|^updateJson=')
    check "build: local.properties and sign dir owner-only during gradle" [ "$(tr '\n' ' ' < "$W/gradle.log.perm")" = "600 700 " ]
    check "build: local.properties names the throwaway keystore" grep -qx "ANDROID_DEBUG_KEYSTORE=$W/home/sign/debug.keystore" "$W/gradle.log.props"
    check "build: throwaway keystore opens as upstream expects (android/androiddebugkey)" grep -qx opened "$W/gradle.log.ks"
    check "build: gradle builds the native libraries with NDK r30 (30.0.16248370), set after the namespace" sh -c \
        'grep -A1 -x "    namespace = \"io.github.xiaotong6666.fusehide\"" "$1" | tail -n1 | grep -qx "    ndkVersion = \"30.0.16248370\""' _ "$W/gradle.log.gradle"
    check "build: one ndkVersion line, rest of app/build.gradle.kts unchanged" sh -c \
        'grep -v "^    ndkVersion = " "$1" | cmp -s - "$2"' _ "$W/gradle.log.gradle" "$ROOT/app/build.gradle.kts"
    check "build: uihelper's Gradle plugin asks for the JDK 21 toolchain the image has" \
        grep -qx '        languageVersion.set(JavaLanguageVersion.of(21))' "$W/gradle.log.plugin"
    check "build: rest of the uihelper plugin build file unchanged" sh -c \
        'diff "$1" "$2" | grep "^[<>]" | tr "\n" " " | grep -qx "< .*JavaLanguageVersion.of(17)) > .*JavaLanguageVersion.of(21)) "' _ \
        "$ROOT/uihelper/gradle/sfcompose-plugin/build.gradle.kts" "$W/gradle.log.plugin"
    check "build: native host tests run before gradle" sh -c 'head -n1 "$1" | grep -qx native-tests' _ "$W/gradle.log"
    check "build: gradle runs the unit tests and the release build" grep -qx 'gradlew --no-daemon :app:testDebugUnitTest :app:assembleRelease' "$W/gradle.log"
    check "build: sign dir removed after success" [ ! -e "$W/home/sign" ]
    check "build: local.properties removed after success" [ ! -e "$W/local.properties" ]

    make_work fail; STUB_FAIL=1 run_build; rc=$?
    check "failed gradle: build fails" [ "$rc" != 0 ]
    check "failed gradle: sign dir removed" [ ! -e "$W/home/sign" ]
    check "failed gradle: local.properties removed" [ ! -e "$W/local.properties" ]
else
    skip "build cases: no keytool"
fi

make_work norun; T_RUN=x run_build; rc=$?
check "bad run number: build refused" [ "$rc" != 0 ]
make_work url; T_SERVER='https://forge.example.invalid/a|b' run_build; rc=$?
check "URL with sed metacharacters: build refused" [ "$rc" != 0 ]
make_work moved; sed -i 's/^version=.*/version=1.0/' "$W/template/module/module.prop"; run_build; rc=$?
check "upstream version line moved: build refused" [ "$rc" != 0 ]
make_work ndk; sed -i 's|^    namespace = .*|&\n    ndkVersion = "29.0.14206865"|' "$W/app/build.gradle.kts"; run_build; rc=$?
check "upstream names its own ndkVersion: build refused" [ "$rc" != 0 ]
make_work ns; sed -i 's|^    namespace = .*|    namespace = "other"|' "$W/app/build.gradle.kts"; run_build; rc=$?
check "upstream namespace line moved: build refused" [ "$rc" != 0 ]
make_work jdk; sed -i 's|JavaLanguageVersion.of(17)|JavaLanguageVersion.of(11)|' "$W/uihelper/gradle/sfcompose-plugin/build.gradle.kts"; run_build; rc=$?
check "uihelper plugin toolchain line changed upstream: build refused" sh -c '[ "$1" != 0 ] && grep -q "Java toolchain line not found" "$2"' _ "$rc" "$W/build.out"

# release step (module-ci.sh): the signed zip is published byte for byte, its module.prop must already
# hold the release values, and a versionCode not above the last published one is refused. The
# functions and statements are cut from module-ci.sh; api() is a stub serving a release list.
fn() { sed -n "/^$1() {\$/,/^}\$/p" "$CI"; }
R="$SCRATCH/rel"; mkdir -p "$R"
{
    echo 'set -euo pipefail'
    sed -n '/^log() /p; /^die() /p; /^prop_get() /p; /^sha() /p' "$CI"
    sed -n '/^jget() /,/^print(d)/p' "$CI"
    fn check_built_prop; fn last_published_vc
    echo 'api() { [ "$2" = "/releases?draft=false&limit=50" ] || exit 9; [ -n "${LIST_FAIL:-}" ] && return 22; cat "$LIST"; }'
} > "$R/lib.sh"
check "release: helpers found in module-ci.sh" sh -c 'grep -q "^check_built_prop() {" "$1" && grep -q "^last_published_vc() {" "$1" && grep -q "^jget() " "$1"' _ "$R/lib.sh"
publish_stmts="$(sed -n '/^check_built_prop "\$REL\/built.prop"$/,/^unzip -tq "\$ZIP"/p' "$CI")"
check "release: publish statements found in module-ci.sh" [ "$(printf '%s\n' "$publish_stmts" | wc -l)" -ge 3 ]
printf '%s\n' "$publish_stmts" > "$R/publish.sh"

mkzip() {
    rm -rf "$R/z" "$R/module.zip"; mkdir -p "$R/z"
    printf 'id=zygisk_fusehide\nversion=%s\nversionCode=%s\nupdateJson=%s\n' "$1" "$2" "$3" > "$R/z/module.prop"
    printf 'payload\n' > "$R/z/classes.dex"
    (cd "$R/z" && zip -qX "$R/module.zip" module.prop classes.dex)
    unzip -p "$R/module.zip" module.prop > "$R/built.prop"
}
publish() {
    (cd "$R" && REL="$R" ZIP_NAME=FuseHide-v1.240-ci7.zip VERSION=1.240-ci7 VC=240 \
        UPDATE_URL=https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json \
        bash -c '. ./lib.sh; . ./publish.sh; echo "$ZIP"' > "$R/out" 2>&1)
}
FEED=https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json
mkzip 1.240-ci7 240 "$FEED"; publish; rc=$?
check "release: stamped zip accepted" [ "$rc" = 0 ]
check "release: published zip is the built zip byte for byte" cmp -s "$R/module.zip" "$R/FuseHide-v1.240-ci7.zip"
for bad in "1.240 240 $FEED" "1.240-ci7 239 $FEED" "1.240-ci7 240 https://raw.githubusercontent.com/XiaoTong6666/FuseHide/pages/fusehide_zygisk.json"; do
    set -- $bad; rm -f "$R/FuseHide-v1.240-ci7.zip"; mkzip "$1" "$2" "$3"; publish; rc=$?
    check "release: zip with $1/$2/${3##*/} refused" [ "$rc" != 0 ]
    check "release: nothing published for $1/$2/${3##*/}" [ ! -e "$R/FuseHide-v1.240-ci7.zip" ]
done

lvc() { (cd "$R/repo" && LIST="$R/list.json" LIST_FAIL="${LIST_FAIL:-}" UPDATE_JSON_PATH=.forgejo/update.json \
    bash -c '. ../lib.sh; last_published_vc' 2>&1); }
mkdir -p "$R/repo/.forgejo"
printf '{"version": "1.240-ci7", "versionCode": 240}\n' > "$R/repo/.forgejo/update.json"
printf '[{"draft": false, "body": "Built by\\nversionCode 239\\nsha256 x"}, {"draft": true, "body": "versionCode 900"}, {"draft": false, "body": "versionCode 243"}, {"draft": false, "body": null}]' > "$R/list.json"
check "last versionCode: highest published release wins over update.json" [ "$(lvc)" = 243 ]
# the body's lines this script writes are above its first empty line: a versionCode line in the
# changelog text below it (LF or CRLF), or in a hand-made release's text, is not a release's
printf '{"version": "1.240-ci7", "versionCode": 240}\n' > "$R/repo/.forgejo/update.json"
printf '[{"draft": false, "body": "Built by\\nversionCode 241\\nsha256 x\\n\\n### Fork fixes after 1.240-ci7\\nversionCode 900"}, {"draft": false, "body": "hand-made release\\r\\n\\r\\nversionCode 950"}]' > "$R/list.json"
check "last versionCode: a versionCode line in a body's changelog text (after its first blank line) does not count" [ "$(lvc)" = 241 ]
printf '[]' > "$R/list.json"
check "last versionCode: update.json when no release" [ "$(lvc)" = 240 ]
rm -f "$R/repo/.forgejo/update.json"
check "last versionCode: 0 with neither" [ "$(lvc)" = 0 ]
printf '{"versionCode": "24x"}\n' > "$R/repo/.forgejo/update.json"
out="$(lvc)"; rc=$?
check "last versionCode: non-number in update.json fails" [ "$rc" != 0 ]
rm -f "$R/repo/.forgejo/update.json"
out="$(LIST_FAIL=1 lvc)"; rc=$?
check "last versionCode: unreadable release list fails" [ "$rc" != 0 ]
check "release: versionCode refused when not above the last published" \
    grep -qF '[ "$VC" -gt "$LAST_VC" ] || die' "$CI"

# module-ci.sh notes() and the body lines after it, cut from the script and run in a release clone
# whose update.json names the last release 1.0-ci4: the changelog section headed "... after 1.0-ci4"
# as written (backticks, $, quotes, a versionCode line) after a blank line, not the older section or
# what follows "---"; with no such section the body stays as it was
NTD="$R/notes"
rm -rf "$NTD"; mkdir -p "$NTD"; git init -q "$NTD"
printf '%s\n' '{"version": "1.0-ci4", "versionCode": 5}' > "$NTD/u.json"
printf '%s\n' '# Changelog' '' '### Fork fixes after 1.0-ci3' '' '* an older fix' '' '### Fork fixes after 1.0-ci4' '' \
    '* a `ctl.sh` fix for $HOME "quoted"' 'versionCode 9999' '' '---' '' '## 0.9' '' '* upstream text' > "$NTD/CL.md"
(cd "$NTD" && git add -A && git -c user.name=t -c user.email=t@example.invalid -c commit.gpgsign=false commit -qm c)
nt_prog='/^notes() {/,/^\[ -z "$NOTES" \] || BODY=/p'
nt_run() { (cd "$NTD" && CHANGELOG_PATH=CL.md UPDATE_JSON_PATH=u.json SRC_SHA="$(git rev-parse HEAD)" BODY="$(printf 'Built by module-release #1.\nversionCode 6')" \
    bash -c 'set -euo pipefail; eval "$(sed -n "$2" "$1")"; printf "%s" "$BODY"' _ "$CI" "$nt_prog" 2>&1); }
nt_got=$(nt_run)
nt_want=$(printf '%s\n' 'Built by module-release #1.' 'versionCode 6' '' '### Fork fixes after 1.0-ci4' '' '* a `ctl.sh` fix for $HOME "quoted"' 'versionCode 9999')
printf '%s\n' '{"version": "1.0-ci5", "versionCode": 6}' > "$NTD/u.json"
(cd "$NTD" && git add -A && git -c user.name=t -c user.email=t@example.invalid -c commit.gpgsign=false commit -qm c)
nt_none=$(nt_run)
nt_none_want=$(printf 'Built by module-release #1.\nversionCode 6')
check "release body: the changelog section after the last release, as written, after a blank line; not the older one or what follows ---" [ "$nt_got" = "$nt_want" ]
check "release body: no changelog section after the last release: the body as it was" [ "$nt_none" = "$nt_none_want" ]

# readers under pipefail (the lines cut from module-ci.sh, run as it runs them): prop_get takes the
# first value of a key with many lines (module.prop in the zip is build-user data) and is not ended
# by the SIGPIPE of a reader that quit early (status 141, no error line); a .ci-out/src that ends
# before its second line is judged by the source-sha check, not ended in silence by the read
P="$SCRATCH/pipefail"; mkdir -p "$P"
{ printf 'id=x\nversion=v1-first\n'; awk 'BEGIN { for (i = 0; i < 40000; i++) print "version=v0-dup" }'; } > "$P/module.prop"
out="$(bash -c 'set -euo pipefail; eval "$(sed -n "/^prop_get() /p" "$1")"; v="$(prop_get version "$2")"; echo "v=$v"' _ "$CI" "$P/module.prop" 2>&1)"; rc=$?
check "release: prop_get of a key on 40000 lines: the first value, no SIGPIPE exit" [ "$rc:$out" = "0:v=v1-first" ]
printf 'not-a-sha\n' > "$P/src"
out="$(OUT="$P" bash -c 'set -euo pipefail; eval "$(sed -n "/^die() /p; /^{ read -r SRC_SHA/p; /^\[\[ \"\$SRC_SHA\" =~/p" "$1")"' _ "$CI" 2>&1)"; rc=$?
check "release: a .ci-out/src without its second line: stopped by the source-sha check, with its error" [ "$rc:$out" = "1:ERROR: bad source sha" ]

# uninstall.sh (module removal, as root): the hide config snapshot and the pinned app certificate
# FuseHide saved in MediaProvider's device-protected data go with the module. Run with /data/
# pointed at a scratch tree.
U="$SCRATCH/uninstall"
for p in com.android.providers.media.module com.google.android.providers.media.module; do
    for u in 0 10; do
        mkdir -p "$U/data/user_de/$u/$p/shared_prefs" "$U/data/user_de/$u/$p/files"
        for f in hide_config_snapshot.xml hide_config_snapshot.xml.bak other.xml; do : > "$U/data/user_de/$u/$p/shared_prefs/$f"; done
        for f in fusehide_companion_cert fusehide_companion_cert.tmp other.bin; do : > "$U/data/user_de/$u/$p/files/$f"; done
    done
done
check "uninstall: script names /data/user_de" grep -q "/data/user_de/" "$ROOT/template/module/uninstall.sh"
sed "s|/data/|$U/data/|g" "$ROOT/template/module/uninstall.sh" > "$U/uninstall.sh"
sh "$U/uninstall.sh"; rc=$?
check "uninstall: exit 0" [ "$rc" = 0 ]
check "uninstall: snapshot removed for every user and media package" [ -z "$(find "$U/data" -name "hide_config_snapshot.xml*")" ]
check "uninstall: other prefs kept" [ "$(find "$U/data" -name other.xml | wc -l)" = 4 ]
check "uninstall: pinned app certificate removed for every user and media package" [ -z "$(find "$U/data" -name "fusehide_companion_cert*")" ]
check "uninstall: other files kept" [ "$(find "$U/data" -name other.bin | wc -l)" = 4 ]

# build step (module-ci.sh build, run as root in the job container). Python shims come first in
# PATH: setpriv records its argv and the SIGN_* names of the environment it hands on, runs the
# build-user command without changing the uid and never runs a kill (it notes the *TOKEN* names of its
# environment and ends with the next number of kill.plan, 0 without one); chown only records. The
# script copy's BUILD_UID is a uid with no process, or this test's own uid where a surviving
# build-user task is wanted; nothing is ever killed. JAVA_HOME_21/bin/java is a python stand-in for
# the signer: it records its argv, the SIGN_* names of its environment, the mode of the jar's
# directory and the sha256 of its input; sign appends a marker, verify accepts only a marked zip and
# prints the certificate digest STUB_CERT.
B="$SCRATCH/buildmode"; SHIMS="$B/shims"; mkdir -p "$SHIMS" "$B/home" "$B/tmp" "$B/jdk/bin"
printf '%s\n' '#!/usr/bin/env python3' 'import os, sys' \
    'log = os.path.join(os.path.dirname(os.path.abspath(__file__)), "calls.log")' \
    'args = sys.argv[1:]' 'n = 0' \
    'while n < len(args) and args[n].startswith("--"):' '    n += 1' \
    'cmd = args[n:]' \
    'with open(log, "a") as f:' \
    '    f.write("setpriv %s | sign_env=%s\n" % (" ".join(args), ",".join(sorted(k for k in os.environ if k.startswith("SIGN_")))))' \
    'if not cmd:' '    sys.exit(2)' \
    'if cmd[0] == "kill":' '    d = os.path.dirname(log)' \
    '    with open(os.path.join(d, "kill.env"), "a") as f:' \
    '        f.write("tokens=%s\n" % ",".join(sorted(k for k in os.environ if "TOKEN" in k)))' \
    '    plan = os.path.join(d, "kill.plan")' \
    '    rcs = open(plan).read().split() if os.path.exists(plan) else []' \
    '    with open(plan, "w") as f:' '        f.write(" ".join(rcs[1:]))' \
    '    sys.exit(int(rcs[0]) if rcs else 0)' \
    'os.execvp(cmd[0], cmd)' > "$SHIMS/setpriv"
printf '%s\n' '#!/usr/bin/env python3' 'import os, sys' \
    'with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "calls.log"), "a") as f:' \
    '    f.write("chown %s\n" % " ".join(sys.argv[1:]))' > "$SHIMS/chown"
printf '%s\n' '#!/usr/bin/env python3' 'import hashlib, os, shutil, stat, sys' \
    'log = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "shims", "calls.log")' \
    'a = sys.argv[1:]' 'i = a.index("-jar")' 'jar, cmd, rest = a[i + 1], a[i + 2], a[i + 3:]' \
    'h = lambda p: hashlib.sha256(open(p, "rb").read()).hexdigest()' \
    'env = ",".join(sorted(k for k in os.environ if k.startswith("SIGN_")))' \
    'mode = stat.S_IMODE(os.stat(os.path.dirname(jar)).st_mode)' \
    'with open(log, "a") as f:' \
    '    f.write("java %s | sign_env=%s | dir_mode=%o | in=%s\n" % (" ".join(a), env, mode, h(rest[-1])))' \
    'if cmd == "sign":' \
    '    ks = rest[rest.index("--ks") + 1]' \
    '    with open(log, "a") as f:' '        f.write("ks %s %s\n" % (ks, h(ks)))' \
    '    out = rest[rest.index("--out") + 1]' '    shutil.copyfile(rest[-1], out)' \
    '    with open(out, "ab") as f:' '        f.write(b"signed by fixture\n")' \
    '    sys.exit(0)' \
    'if not open(rest[-1], "rb").read().endswith(b"signed by fixture\n"):' \
    '    print("DOES NOT VERIFY")' '    sys.exit(1)' \
    'print("Verifies")' 'print("Verified using v1 scheme (JAR signing): false")' \
    'print("Verified using v2 scheme (APK Signature Scheme v2): true")' \
    'print("Verified using v3 scheme (APK Signature Scheme v3): false")' \
    'print("Number of signers: 1")' 'print("V2 Signer: certificate DN: CN=fixture")' \
    'print("V2 Signer: certificate SHA-256 digest: " + os.environ["STUB_CERT"])' > "$B/jdk/bin/java"
chmod +x "$SHIMS/setpriv" "$SHIMS/chown" "$B/jdk/bin/java"
printf 'fixture-jar\n' > "$B/apksigner.jar"
JARSHA="$(sha256sum < "$B/apksigner.jar" | cut -d' ' -f1)"
FIXCERT="$(printf 'fixture-cert' | sha256sum | cut -d' ' -f1)"
OTHERCERT="$(printf 'other-cert' | sha256sum | cut -d' ' -f1)"
FIXKS="$(printf 'fixture-keystore-%s' 1)"
FIXB64="$(printf '%s' "$FIXKS" | base64 -w0)"
FIXKSSHA="$(printf '%s' "$FIXKS" | sha256sum | cut -d' ' -f1)"
BM_PATH="$SHIMS:/usr/local/bin:/usr/bin:/bin"
NOUID=3999999
bm_work() {
    BW="$B/$1"; rm -rf "$BW"; mkdir -p "$BW/.forgejo"
    sed "s/^BUILD_UID=1000\$/BUILD_UID=$2/" "$CI" > "$BW/.forgejo/module-ci.sh"
    [ "$(grep -c "^BUILD_UID=$2\$" "$BW/.forgejo/module-ci.sh")" = 1 ] || return 1
    printf '%s\n' "UPSTREAM_URL='${T_UP-}'" 'UPSTREAM_BRANCH=main' "SIGN_CERT_SHA256='${T_PIN-$FIXCERT}'" "APKSIGNER_JAR='$B/apksigner.jar'" \
        "APKSIGNER_JAR_SHA256='${T_JARSHA-$JARSHA}'" 'build() {' '    tr "\0" "\n" < "/proc/$$/environ" > "$OUT/bu-env"' \
        '    printf "zip\n" > "$OUT/module.zip"' "    ${T_BUILD:-:}" '}' > "$BW/.forgejo/module-ci.conf"
    git -C "$BW" init -q && git -C "$BW" add -A &&
        git -C "$BW" -c user.name=fixture -c user.email=fixture@example.invalid commit -qm fixture
}
# the runner's command files as forgejo-runner 13.3.0 makes them (act/runner/step.go: mode 0666 in one
# folder, GITHUB_* and FORGEJO_* name the same files); BM_ENV names them to run_bm
bm_runner() {
    ACT="$B/act"; rm -rf "$ACT"; mkdir -p "$ACT"; chmod 755 "$ACT"
    BM_ENV=(GITHUB_ACTIONS=true FORGEJO_ACTIONS=true "FORGEJO_TOKEN=$(printf 'fixture-%s' forge)" "GITHUB_TOKEN=$(printf 'fixture-%s' forge)")
    local p
    for p in ENV:envs.txt PATH:pathcmd.txt OUTPUT:outputcmd.txt STATE:statecmd.txt STEP_SUMMARY:SUMMARY.md; do
        : > "$ACT/${p#*:}"; chmod 666 "$ACT/${p#*:}"
        BM_ENV+=("GITHUB_${p%%:*}=$ACT/${p#*:}" "FORGEJO_${p%%:*}=$ACT/${p#*:}")
    done
}
BM_ENV=()
run_bm() {
    : > "$SHIMS/calls.log"; : > "$SHIMS/kill.env"; printf '%s' "${T_KILLS:-}" > "$SHIMS/kill.plan"
    [ "$(env -i PATH="$BM_PATH" bash -c 'command -v setpriv')" = "$SHIMS/setpriv" ] || return 99
    (cd "$B" && env -i PATH="$BM_PATH" HOME="$B/home" TMPDIR="$B/tmp" SERVER_URL=https://forge.example.invalid \
        REPOSITORY=owner/FuseHide BASE_SHA="$(git -C "$BW" rev-parse HEAD)" RUN_NUMBER=7 \
        JAVA_HOME_21="$B/jdk" STUB_CERT="${T_CERT:-$FIXCERT}" SIGN_KEYSTORE_B64="$FIXB64" SIGN_KEY_ALIAS=forkkey \
        SIGN_STORE_PASSWORD="$PW" SIGN_KEY_PASSWORD="${T_KEYPW-$PW}" ${BM_ENV[@]+"${BM_ENV[@]}"} \
        bash "$BW/.forgejo/module-ci.sh" build "$BW") > "$BW.out" 2>&1
}
# line number of the first line of calls.log matching $1 (0: none)
first_at() { grep -n -m1 -- "$1" "$SHIMS/calls.log" | cut -d: -f1 | grep . || echo 0; }
last_at() { grep -n -- "$1" "$SHIMS/calls.log" | tail -n1 | cut -d: -f1 | grep . || echo 0; }

check "kill check: live_tasks_of found in module-ci.sh" grep -q '^live_tasks_of() {$' "$CI"
fn live_tasks_of > "$B/tasks.sh"
lt() { bash -c '. "$1"; live_tasks_of "$2"' _ "$B/tasks.sh" "$1"; }
check "kill check: a running task of this uid is listed" [ -n "$(lt "$(id -u)")" ]
check "kill check: a uid without processes lists nothing" [ -z "$(lt "$NOUID")" ]
(sh -c 'exit 0' & echo $! > "$B/zpid"; exec sleep 3) & zparent=$!
sleep 0.5
zpid="$(cat "$B/zpid")"
if grep -q '^State:[[:space:]]*Z' "/proc/$zpid/status" 2>/dev/null; then
    check "kill check: a zombie of this uid is not listed" sh -c '! printf "%s\n" "$1" | grep -qx "/proc/$2/task/$2"' _ "$(lt "$(id -u)")" "$zpid"
    check "kill check: its live parent is" sh -c 'printf "%s\n" "$1" | grep -qx "/proc/$2/task/$2"' _ "$(lt "$(id -u)")" "$zparent"
else
    skip "kill check: no zombie to look at"
fi
kill "$zparent" 2>/dev/null; wait "$zparent" 2>/dev/null

bm_work alive "$(id -u)" && run_bm; rc=$?
check "build step: a build-user task that survives the kill stops the build" sh -c '[ "$1" != 0 ] && [ "$1" != 99 ]' _ "$rc"
check "build step: the survivor is named" grep -q 'survived the kill' "$BW.out"
check "build step: the kill was repeated, never run" [ "$(grep -c ' kill -9 -- -1 ' "$SHIMS/calls.log")" -gt 1 ]
check "build step: the kill ends its options before -1 (procps kill reads a bare -1 as an option)" \
    sh -c 'n="$(grep -c "^setpriv .* kill " "$1")"; [ "$n" -gt 0 ] && [ "$(grep -c "^setpriv .* --clear-groups kill -9 -- -1 | " "$1")" = "$n" ]' _ "$SHIMS/calls.log"
bm_work gone "$NOUID" && run_bm; rc=$?
check "build step: no build-user task left: build done" [ "$rc" = 0 ]
check "build step: module zip left in .ci-out" [ -f "$BW/.ci-out/module.zip" ]
check "signing: the build user's environment holds no SIGN_* variable" \
    sh -c '[ -s "$1" ] && ! grep -q "^SIGN_" "$1"' _ "$BW/.ci-out/bu-env"
check "build user: Gradle home is a fresh one in the job workspace, not the runner's shared /ci/gradle" \
    grep -qx "GRADLE_USER_HOME=$BW/.ci-home/gradle" "$BW/.ci-out/bu-env"
check "signing: setpriv hands no SIGN_* variable on" \
    sh -c 'grep -q "^setpriv .* build-user " "$1" && ! grep "^setpriv " "$1" | grep -qv " | sign_env=\$"' _ "$SHIMS/calls.log"
check "signing: no secret in any argv or in the build log" \
    sh -c '! grep -qF -e "$2" -e "$3" "$1" && ! grep -qF -e "$2" -e "$3" "$4"' _ "$SHIMS/calls.log" "$PW" "$FIXB64" "$BW.out"
check "signing: the signer runs after the last kill" \
    sh -c '[ "$1" -gt 0 ] && [ "$2" -gt 0 ] && [ "$1" -gt "$2" ]' _ "$(first_at '^java ')" "$(last_at ' kill -9 -- -1 ')"
check "signing: passwords reach the signer only as its environment" \
    grep -q -- '--ks-pass env:SIGN_STORE_PASSWORD --key-pass env:SIGN_KEY_PASSWORD .* | sign_env=SIGN_KEY_PASSWORD,SIGN_STORE_PASSWORD | ' "$SHIMS/calls.log"
check "signing: v2 only" \
    grep -q -- ' sign --v1-signing-enabled false --v2-signing-enabled true --v3-signing-enabled false --v4-signing-enabled false ' "$SHIMS/calls.log"
ksline="$(grep -m1 '^ks ' "$SHIMS/calls.log")"; ksdir="$(dirname "$(printf '%s' "$ksline" | cut -d' ' -f2)" 2>/dev/null)"
check "signing: key and pinned jar copy in a root-only directory, removed after" \
    sh -c '[ "${2##* }" = "$3" ] && grep -q -- "-jar $1/apksigner.jar sign .* | dir_mode=700 | " "$4" && [ -n "$1" ] && [ ! -e "$1" ]' \
    _ "$ksdir" "$ksline" "$FIXKSSHA" "$SHIMS/calls.log"
check "signing: the published zip is the verified one" \
    sh -c 'grep -q " verify .* | in=$(sha256sum < "$2" | cut -d" " -f1)\$" "$1" && tail -n1 "$2" | grep -qx "signed by fixture"' \
    _ "$SHIMS/calls.log" "$BW/.ci-out/module.zip"

# the runner gives the next step, which has the release token, what its command files hold: while the
# build user's code runs they are closed to him, a changed one stops the build before the signer, and
# the kill, which runs as that user, carries none of the step's automatic tokens
bm_stopped() { # $1 text of the error, rc in $rc
    [ "$rc" != 0 ] && [ "$rc" != 99 ] && grep '^ERROR: ' "$BW.out" | grep -qF -e "$1" &&
        [ "$(first_at '^java ')" = 0 ] && [ ! -e "$BW/.ci-out/desc" ]
}
bm_runner
T_BUILD="stat -c '%a %n' $ACT/* > \"\$OUT/cmd-modes\"" bm_work cmdfiles "$NOUID" && run_bm; rc=$?
check "command files: a build that leaves them alone is done" \
    sh -c '[ "$1" = 0 ] && grep -q "build done" "$2" && [ -f "$3" ]' _ "$rc" "$BW.out" "$BW/.ci-out/module.zip"
check "command files: all five are closed to the build user while his code runs" \
    sh -c '[ "$(grep -c "^600 " "$1")" = 5 ] && [ "$(wc -l < "$1")" = 5 ]' _ "$BW/.ci-out/cmd-modes"
check "kill: none of the step's tokens in its environment, which the build user can read" \
    sh -c '[ -s "$1" ] && ! grep -qvx "tokens=" "$1"' _ "$SHIMS/kill.env"
for f in envs.txt pathcmd.txt outputcmd.txt statecmd.txt SUMMARY.md; do
    bm_runner
    T_BUILD="printf 'BASH_ENV=/evil\\n' >> $ACT/$f" bm_work "cmd-$f" "$NOUID" && run_bm; rc=$?
    check "command files: a line added to $f stops the build before the signer" bm_stopped "command files were changed"
done
bm_runner
T_BUILD="cp $ACT/envs.txt $ACT/n; chmod 600 $ACT/n; mv $ACT/n $ACT/envs.txt" bm_work cmdswap "$NOUID" && run_bm; rc=$?
check "command files: another file in the place of envs.txt stops the build" bm_stopped "command files were changed"
bm_runner; chmod 777 "$ACT"
bm_work cmddir "$NOUID" && run_bm; rc=$?
check "command files: a folder others can write to stops the build before the build user runs" \
    sh -c '[ "$1" = 0 ] && ! grep -q " build-user " "$2"' _ "$(bm_stopped "others can write in the folder"; echo $?)" "$SHIMS/calls.log"
bm_runner; mv "$ACT/envs.txt" "$ACT/real"; ln -s real "$ACT/envs.txt"
bm_work cmdlink "$NOUID" && run_bm; rc=$?
check "command files: a link stops the build" bm_stopped "is not a regular file of this user"
for v in GITHUB_ACTIONS FORGEJO_ACTIONS; do
    BM_ENV=("$v=true")
    bm_work "cmdnone-$v" "$NOUID" && run_bm; rc=$?
    check "command files: a runner ($v) that names none stops the build" bm_stopped "the runner names no GITHUB_ENV"
done
BM_ENV=()
# a kill that the build user's code ended first (137) does not count, even when nothing of him is seen
bm_work killed "$NOUID" && T_KILLS='137 143 0' run_bm; rc=$?
check "kill: one that was itself ended is repeated until one ran to its end" \
    sh -c '[ "$1" = 0 ] && [ "$(grep -c " kill -9 -- -1 " "$2")" = 3 ]' _ "$rc" "$SHIMS/calls.log"
bm_work neverkilled "$NOUID" && T_KILLS="$(printf '137 %.0s' $(seq 1 40))" run_bm; rc=$?
check "kill: one that never runs to its end stops the build" bm_stopped "survived the kill (exit 137)"

bm_work nosecret "$NOUID" && T_KEYPW='' run_bm; rc=$?
check "missing signing secret: build refused before the build user ran" \
    sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && grep -q "SIGN_KEY_PASSWORD is not set" "$2" && ! grep -q " build-user " "$3"' \
    _ "$rc" "$BW.out" "$SHIMS/calls.log"
check "missing signing secret: no zip" [ ! -e "$BW/.ci-out/module.zip" ]
bm_work mismatch "$NOUID" && T_CERT="$OTHERCERT" run_bm; rc=$?
check "signer certificate mismatch: build stopped" \
    sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && grep -q "is not SIGN_CERT_SHA256" "$2"' _ "$rc" "$BW.out"
check "signer certificate mismatch: nothing to publish" [ ! -e "$BW/.ci-out/module.zip" ]
T_BUILD='printf "%040d\n\n" 0 > "$OUT/src"' bm_work forgedsrc "$NOUID" && run_bm; rc=$?
check "build-user record: a rewritten source record is replaced by root's after the kill" \
    sh -c '[ "$1" = 0 ] && [ "$(head -n1 "$2")" = "$(git -C "$3" rev-parse HEAD)" ]' _ "$rc" "$BW/.ci-out/src" "$BW"
# root writes "$OUT/desc" after the kill: a link the build user left there must not redirect that write
printf 'keep\n' > "$B/victim"
T_BUILD='ln -sf "$OUT/../../victim" "$OUT/desc"' bm_work linkdesc "$NOUID" && run_bm; rc=$?
check "build-user record: a link left as desc stops the build before root writes through it or signs" \
    sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && grep -q "desc is not a regular file" "$2" && [ "$3" = 0 ] && [ "$(cat "$4")" = keep ]' \
    _ "$rc" "$BW.out" "$(first_at '^java ')" "$B/victim"
# upstream (a local repo here): the release builds the dispatched commit only. Upstream commits that
# commit lacks stop the build before the build user runs; nothing is merged.
mkup() { UP="$B/up-$1"; rm -rf "$UP"; git clone -q "$BW" "$UP" && git -C "$UP" checkout -q -B main &&
    { [ -z "${2:-}" ] || { printf 'upstream change\n' > "$UP/upstream.txt" && git -C "$UP" add upstream.txt &&
        git -C "$UP" -c user.name=fixture -c user.email=fixture@example.invalid commit -qm "upstream change"; }; }; }
T_UP="$B/up-upnew" bm_work upnew "$NOUID" && mkup upnew new && run_bm; rc=$?
check "upstream with commits main lacks: build stopped before the build user ran" \
    sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && grep -q "upstream has new commits" "$2" && ! grep -q " build-user " "$3"' \
    _ "$rc" "$BW.out" "$SHIMS/calls.log"
check "upstream with commits main lacks: nothing merged, no zip" \
    sh -c '[ ! -e "$1/upstream.txt" ] && [ -z "$(git -C "$1" rev-list --merges HEAD)" ] && [ ! -e "$1/.ci-out/module.zip" ]' _ "$BW"
T_UP="$B/up-upold" bm_work upold "$NOUID" && mkup upold && run_bm; rc=$?
check "upstream already in main: build done from the dispatched commit" \
    sh -c '[ "$1" = 0 ] && [ "$(head -n1 "$2/.ci-out/src")" = "$(git -C "$2" rev-parse HEAD)" ] && [ -f "$2/.ci-out/module.zip" ]' _ "$rc" "$BW"
T_JARSHA="$OTHERCERT" bm_work jarpin "$NOUID" && run_bm; rc=$?
check "signer jar not the pinned one: build stopped, signer never ran, no zip" \
    sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && [ "$2" = 0 ] && [ ! -e "$3" ]' _ "$rc" "$(first_at '^java ')" "$BW/.ci-out/module.zip"
T_PIN='' bm_work nopin "$NOUID" && run_bm; rc=$?
check "certificate pin missing: build refused before the build user ran" \
    sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && ! grep -q " build-user " "$2"' _ "$rc" "$SHIMS/calls.log"
check "config: the certificate pin is the fork's, and the workflow never overrides it" \
    sh -c '[ "$(env -i bash -c ". \"\$1\"; printf %s \"\$SIGN_CERT_SHA256\"" _ "$1")" = "$3" ] && ! grep -q SIGN_CERT_SHA256 "$2"' \
    _ "$CONF" "$ROOT/.forgejo/workflows/module-release.yml" 1b402993579aa2b445a89091455ac000c51bcebe6bac6f11be6e3ec6f9d95903

# release env: an environment entry whose name is no shell identifier stays exported in bash and
# reaches every child; release mode must drop it. Real: the start block cut from module-ci.sh, then a
# child (env) that records its environment.
XW="$SCRATCH/release-xenv"; rm -rf "$XW"; mkdir -p "$XW"
{ echo 'set -euo pipefail'; sed -n '/^# bash hands environment entries whose names are no shell identifier/,/^fi$/p' "$ROOT/.forgejo/module-ci.sh"; echo 'env > "$XENV_OUT"'; } > "$XW/x.sh"
if (cd "$XW" && env 'X-TOKEN=fixture' 'A.B-TOKEN=fixture' XENV_OUT="$XW/env" bash "$XW/x.sh" release) > "$XW/err" 2>&1 && grep -q '^XENV_OUT=' "$XW/env" && ! grep -q -e '^X-TOKEN=' -e '^A\.B-TOKEN=' "$XW/env"; then
    ok "release env: an environment entry whose name is no shell identifier (X-TOKEN=..., A.B-TOKEN=...) reaches no child of release mode, the other variables do"
else
    no "release env: an environment entry whose name is no shell identifier (X-TOKEN=..., A.B-TOKEN=...) reaches no child of release mode, the other variables do: $(grep -c -e '^X-TOKEN=' -e '^A\.B-TOKEN=' "$XW/env" 2>/dev/null) in the child, $(tail -n 1 "$XW/err")"
fi

# release token: the token is a shell variable of module-ci.sh only; no child (curl, git, python3,
# unzip) carries it in its environment, and the workflow's fetch of module-ci.sh runs without it.
# Real: the statements from the RELEASE_TOKEN check through git_auth(), cut from module-ci.sh, and
# the Release step's run block, cut from the workflow; stubbed: curl, git and bash, which record
# whether RELEASE_TOKEN is in their environment.
EW="$SCRATCH/release-env"; mkdir -p "$EW/bin"
{
    echo 'set -euo pipefail'
    echo 'SERVER_URL=https://forge.invalid REPOSITORY=example/mod'
    awk '/^: "\$\{RELEASE_TOKEN:\?\}"/ { on = 1 } on { print } on && /^git_auth\(\) \{/ { g = 1 } g && /^}$/ { exit }' "$CI"
    echo 'api GET /releases > /dev/null'
    echo 'git_auth version > /dev/null'
} > "$EW/env.sh"
awk '/^      - name: Release/ { r = 1; next } r && /^        run: \|/ { on = 1; next }
     on && /^          / { sub(/^          /, ""); print; next } on { exit }' \
    "$ROOT/.forgejo/workflows/module-release.yml" > "$EW/step.sh"
for t in curl git bash; do
    printf '#!/bin/sh\nif [ -n "${RELEASE_TOKEN+x}${FORGEJO_TOKEN+x}${GITHUB_TOKEN+x}" ]; then echo "%s token-in-env"; else echo "%s clean"; fi >> "%s"\n' "$t" "$t" "$EW/calls" > "$EW/bin/$t"
    chmod 755 "$EW/bin/$t"
done
REALBASH="$(command -v bash)"
: > "$EW/calls"
if ! grep -q '^git_auth() {' "$EW/env.sh" || ! grep -q '^api() {' "$EW/env.sh"; then
    no "release token: RELEASE_TOKEN check, api() or git_auth() not found in module-ci.sh"
elif env PATH="$EW/bin:$PATH" TMPDIR="$EW" FORGEJO_TOKEN="$(printf 'fixture-%s' forge)" GITHUB_TOKEN="$(printf 'fixture-%s' gh)" RELEASE_TOKEN=fixture-token RUN_NUMBER=7 "$REALBASH" "$EW/env.sh" > "$EW/err" 2>&1 \
    && [ "$(sort "$EW/calls" | tr '\n' ' ')" = "curl clean git clean " ]; then
    ok "release token: module-ci.sh runs curl and git without RELEASE_TOKEN, FORGEJO_TOKEN or GITHUB_TOKEN in their environment"
else
    no "release token: in a child's environment: $(tr '\n' ' ' < "$EW/calls") $(tail -n 1 "$EW/err")"
fi
: > "$EW/calls"
if ! grep -q 'module-ci.sh release' "$EW/step.sh"; then
    no "release token: the Release step's run block was not found in the workflow"
elif (cd "$EW" && env PATH="$EW/bin:$PATH" FORGEJO_TOKEN="$(printf 'fixture-%s' forge)" GITHUB_TOKEN="$(printf 'fixture-%s' gh)" RELEASE_TOKEN=fixture-token SERVER_URL=https://forge.invalid \
        REPOSITORY=example/mod BASE_SHA=0123 "$REALBASH" -e step.sh) > "$EW/step.err" 2>&1 \
    && [ "$(cat "$EW/calls" | tr '\n' ' ')" = "curl clean bash token-in-env " ]; then
    ok "release token: the Release step fetches module-ci.sh without RELEASE_TOKEN, FORGEJO_TOKEN or GITHUB_TOKEN, the script gets it"
else
    no "release token: Release step children: $(tr '\n' ' ' < "$EW/calls") $(tail -n 1 "$EW/step.err")"
fi

# release mode end to end: the real `module-ci.sh release` with this repo's module-ci.conf. The forge is
# a curl shim first in PATH that serves the release API from files and stops on any request it does not
# know; git is real, with the forge's clone URL rewritten to a local bare repo (the forge host is
# .invalid, so nothing can reach a network).
RM="$SCRATCH/release-mode"; mkdir -p "$RM/shims" "$RM/home" "$RM/tmp"
cat > "$RM/shims/curl" <<'EOF'
#!/usr/bin/env python3
import json, os, shutil, subprocess, sys
st = os.environ["SHIM_STATE"]
srv = "https://forge.example.invalid"
api = srv + "/api/v1/repos/owner/FuseHide"
a, i, opt = sys.argv[1:], 0, {"-H": [], "-F": []}
url = method = out = wfmt = data = None
while i < len(a):
    x = a[i]
    if x in ("--connect-timeout", "--max-time", "--retry"):
        i += 2; continue
    if x in ("-X", "-o", "-w", "-d", "-H", "-F"):
        v = a[i + 1]; i += 2
        if x == "-X": method = v
        elif x == "-o": out = v
        elif x == "-w": wfmt = v
        elif x == "-d": data = v
        else: opt[x].append(v)
        continue
    if x.startswith("-"):
        i += 1; continue
    url = x; i += 1
method = method or "GET"
auth = "no"
for h in opt["-H"]:
    if h.startswith("@") and open(h[1:]).read().startswith("Authorization: token "):
        auth = "yes"
def log(s):
    with open(os.path.join(st, "calls"), "a") as f: f.write(s + "\n")
def fail(code=22):
    sys.exit(code)
def send(path):
    if out: shutil.copyfile(path, out)
    else: sys.stdout.buffer.write(open(path, "rb").read())
p = url[len(api):] if url.startswith(api) else url
with open(os.path.join(st, "argv"), "a") as f: f.write(" ".join(a) + "\n")
log("%s %s auth=%s" % (method, p, auth))
published = os.path.exists(os.path.join(st, "published"))
tag, name = os.environ["SHIM_TAG"], os.environ["SHIM_ZIP"]
if wfmt == "%{http_code}" and p in ("/releases/tags/" + tag, "/tags/" + tag):
    print(404, end=""); sys.exit(0)
if (method, p) == ("GET", "/releases?draft=false&limit=50"):
    print("[]"); sys.exit(0)
if (method, p) == ("POST", "/releases"):
    open(os.path.join(st, "draft.json"), "w").write(data); print('{"id": 11}'); sys.exit(0)
if (method, p) == ("POST", "/releases/11/assets?name=" + name):
    if os.environ.get("SHIM_FAIL") == "upload": fail()
    shutil.copyfile(opt["-F"][0].split("=@", 1)[1], os.path.join(st, "asset")); print('{"id": 21}'); sys.exit(0)
if (method, p) == ("GET", "/releases/11/assets/21"):
    print(json.dumps({"browser_download_url": srv + "/attachments/0001"})); sys.exit(0)
if (method, p) == ("GET", srv + "/attachments/0001"):
    send(os.path.join(st, "asset")); sys.exit(0)
if (method, p) == ("PATCH", "/releases/11"):
    open(os.path.join(st, "publish.json"), "w").write(data); open(os.path.join(st, "published"), "w").close()
    print("{}"); sys.exit(0)
if (method, p) == ("GET", "/tags/" + tag) and published:
    sha = json.load(open(os.path.join(st, "publish.json")))["target_commitish"]
    print(json.dumps({"commit": {"sha": sha}})); sys.exit(0)
if (method, p) == ("GET", srv + "/owner/FuseHide/releases/download/%s/%s" % (tag, name)) and published:
    send(os.path.join(st, "asset")); sys.exit(0)
if (method, p) == ("GET", "/releases/11"):
    print(json.dumps({"draft": not published})); sys.exit(0)
if (method, p) == ("DELETE", "/releases/11"):
    print("{}"); sys.exit(0)
if (method, p) == ("GET", srv + "/owner/FuseHide/raw/branch/main/.forgejo/update.json"):
    r = subprocess.run(["git", "--git-dir", os.path.join(st, "forge.git"), "show", "main:.forgejo/update.json"], capture_output=True)
    if r.returncode: fail()
    sys.stdout.buffer.write(r.stdout); sys.exit(0)
log("UNEXPECTED " + " ".join(a))
sys.exit(99)
EOF
chmod +x "$RM/shims/curl"
# git shim: with SHIM_FAIL=race1 (race on the first push) or raceall (on every push) it lands a foreign
# commit on the forge's main right before the push, as another commit to main between the release's
# fetch and its push would; with lostreply the first push lands but answers failure, as one whose reply
# was lost does; every other call runs the real git
cat > "$RM/shims/git" <<'EOF'
#!/usr/bin/env bash
real="$(PATH=/usr/local/bin:/usr/bin:/bin command -v git)"
if [ "${1:-}" = push ] && { [ "$SHIM_FAIL" = race1 ] || [ "$SHIM_FAIL" = raceall ]; }; then
    n=$(($(cat "$SHIM_STATE/pushes" 2>/dev/null || echo 0) + 1)); echo "$n" > "$SHIM_STATE/pushes"
    if [ "$SHIM_FAIL" = raceall ] || [ "$n" = 1 ]; then
        g=("$real" --git-dir "$SHIM_STATE/forge.git")
        blob="$(printf 'foreign %s\n' "$n" | "${g[@]}" hash-object -w --stdin)" &&
            tree="$({ "${g[@]}" ls-tree main; printf '100644 blob %s\tforeign-%s.txt\n' "$blob" "$n"; } | "${g[@]}" mktree)" &&
            c="$("${g[@]}" -c user.name=foreign -c user.email=foreign@example.invalid commit-tree "$tree" -p main -m "foreign $n")" &&
            "${g[@]}" update-ref refs/heads/main "$c" || exit 98
    fi
fi
if [ "${1:-}" = push ] && [ "$SHIM_FAIL" = lostreply ]; then
    n=$(($(cat "$SHIM_STATE/pushes" 2>/dev/null || echo 0) + 1)); echo "$n" > "$SHIM_STATE/pushes"
    if [ "$n" = 1 ]; then "$real" "$@" || exit 98; exit 1; fi
fi
exec "$real" "$@"
EOF
chmod +x "$RM/shims/git"
RM_CHANGELOG="$(env -i bash -c '. "$1"; printf %s "$CHANGELOG_PATH"' _ "$CONF")"
RM_FEED=https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json
# $1 case name; $2 nonempty: the dispatched commit lacks the changelog file; $3 the version main's
# update.json names (default 1.390-ci6). Leaves RS (shim state), RW (workspace), RBASE (dispatched commit).
rm_setup() {
    RS="$RM/$1/state" RW="$RM/$1/work"; local s="$RM/$1/src"
    mkdir -p "$RS" "$RW/.ci-out" "$s/.forgejo" "$RM/$1/run"
    git init -q --bare "$RS/forge.git" && git -C "$RS/forge.git" symbolic-ref HEAD refs/heads/main &&
    git init -q "$s" && cp "$CONF" "$s/.forgejo/module-ci.conf" &&
    printf '{"version": "%s", "versionCode": 390, "zipUrl": "", "changelog": ""}\n' "${3:-1.390-ci6}" > "$s/.forgejo/update.json" || return 1
    if [ -z "${2:-}" ] && [ -n "$RM_CHANGELOG" ]; then
        mkdir -p "$s/$(dirname "$RM_CHANGELOG")" && cp "$ROOT/$RM_CHANGELOG" "$s/$RM_CHANGELOG" || return 1
    fi
    git -C "$s" add -A && git -C "$s" -c user.name=fixture -c user.email=fixture@example.invalid commit -qm fixture &&
        git -C "$s" push -q "$RS/forge.git" HEAD:refs/heads/main || return 1
    RBASE="$(git -C "$s" rev-parse HEAD)"
    printf '[url "%s"]\n\tinsteadOf = https://forge.example.invalid/owner/FuseHide.git\n' "$RS/forge.git" > "$RM/$1/gitconfig"
    mkdir -p "$RM/$1/z" && printf 'id=zygisk_fusehide\nversion=1.400-ci7\nversionCode=400\nupdateJson=%s\n' "$RM_FEED" > "$RM/$1/z/module.prop" &&
        printf 'payload\n' > "$RM/$1/z/classes.dex" && (cd "$RM/$1/z" && zip -qX "$RW/.ci-out/module.zip" module.prop classes.dex) || return 1
    printf '%s\n\n' "$RBASE" > "$RW/.ci-out/src"; printf '\n' > "$RW/.ci-out/desc"
}
rm_run() {
    local path="$RM/shims:/usr/local/bin:/usr/bin:/bin"
    [ "$(env -i PATH="$path" bash -c 'command -v curl')" = "$RM/shims/curl" ] || return 99
    (cd "$RM/$1/run" && env -i PATH="$path" HOME="$RM/home" TMPDIR="$RM/tmp" LANG=C.UTF-8 \
        GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL="$RM/$1/gitconfig" GIT_TERMINAL_PROMPT=0 \
        SHIM_STATE="$RS" SHIM_TAG=v1.400-ci7 SHIM_ZIP=FuseHide-v1.400-ci7.zip SHIM_FAIL="${2:-}" \
        SERVER_URL=https://forge.example.invalid REPOSITORY=owner/FuseHide BASE_SHA="$RBASE" RUN_NUMBER=7 \
        RELEASE_TOKEN="$(printf 'fixture-%s' release)" bash "$CI" release "$RW") > "$RM/$1.out" 2>&1
}
# line number of the first call matching $1 in the shim log (0: none)
rm_at() { grep -n -m1 -- "$1" "$RS/calls" | cut -d: -f1 | grep . || echo 0; }
rm_feed() { git --git-dir "$RS/forge.git" show main:.forgejo/update.json | jget "$1"; }
eval "$(sed -n '/^jget() /,/^print(d)/p' "$CI")"

rm_setup ok && rm_run ok; rc=$?
check "release mode: publishes and exits 0" [ "$rc" = 0 ]
check "release mode: every forge request was one the release flow makes" sh -c '[ -s "$1" ] && ! grep -q UNEXPECTED "$1"' _ "$RS/calls"
check "release mode: draft, upload, download back, publish, anonymous download, feed check in that order" \
    sh -c '[ "$1" -gt 0 ] && [ "$1" -lt "$2" ] && [ "$2" -lt "$3" ] && [ "$3" -lt "$4" ] && [ "$4" -lt "$5" ] && [ "$5" -lt "$6" ]' \
    _ "$(rm_at '^POST /releases auth=yes$')" "$(rm_at '^POST /releases/11/assets?name=FuseHide-v1.400-ci7.zip auth=yes$')" \
    "$(rm_at '^GET https://forge.example.invalid/attachments/0001 auth=yes$')" "$(rm_at '^PATCH /releases/11 auth=yes$')" \
    "$(rm_at '^GET https://forge.example.invalid/owner/FuseHide/releases/download/v1.400-ci7/FuseHide-v1.400-ci7.zip auth=no$')" \
    "$(rm_at '^GET https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json auth=no$')"
check "release mode: no release deleted after a publish" [ "$(rm_at '^DELETE ')" = 0 ]
rm_body="$(jget body < "$RS/draft.json" 2>/dev/null)"
check "release mode: draft names tag, versionCode and the zip's sha256" \
    sh -c '[ "$1" = v1.400-ci7 ] && [ "$2" = True ] && printf "%s\n" "$3" | grep -qx "versionCode 400" && printf "%s\n" "$3" | grep -qx "sha256 $4  FuseHide-v1.400-ci7.zip"' \
    _ "$(jget tag_name < "$RS/draft.json" 2>/dev/null)" "$(jget draft < "$RS/draft.json" 2>/dev/null)" "$rm_body" \
    "$(sha256sum < "$RW/.ci-out/module.zip" | cut -d' ' -f1)"
check "release mode: the uploaded asset is the built zip byte for byte" cmp -s "$RS/asset" "$RW/.ci-out/module.zip"
check "release mode: published at the dispatched commit" [ "$(jget target_commitish < "$RS/publish.json" 2>/dev/null)" = "$RBASE" ]
check "release mode: update.json in main offers the release" \
    sh -c '[ "$1" = 1.400-ci7 ] && [ "$2" = 400 ] && [ "$3" = https://forge.example.invalid/owner/FuseHide/releases/download/v1.400-ci7/FuseHide-v1.400-ci7.zip ]' \
    _ "$(rm_feed version)" "$(rm_feed versionCode)" "$(rm_feed zipUrl)"
check "release mode: update.json's changelog is the conf's CHANGELOG_PATH at the dispatched commit, and that file is there" \
    sh -c '[ -n "$3" ] && [ "$1" = "https://forge.example.invalid/owner/FuseHide/raw/commit/$2/$3" ] && git --git-dir "$4" cat-file -e "$2:$3"' \
    _ "$(rm_feed changelog)" "$RBASE" "$RM_CHANGELOG" "$RS/forge.git"
check "release mode: the update.json commit sits on the dispatched commit" \
    sh -c '[ "$(git --git-dir "$1" rev-parse main^)" = "$2" ] && [ "$(git --git-dir "$1" log -1 --format=%s main)" = "update.json: 1.400-ci7 (versionCode 400)" ]' _ "$RS/forge.git" "$RBASE"
check "release mode: the token is in no curl argv and not in the output" sh -c '[ -s "$1" ] && ! grep -qF "fixture-release" "$1" "$2"' _ "$RS/argv" "$RM/ok.out"

rm_setup upfail && rm_run upfail upload; rc=$?
check "release mode, upload fails: release stopped" sh -c '[ "$1" != 0 ] && [ "$1" != 99 ]' _ "$rc"
check "release mode, upload fails: the confirmed draft is deleted, nothing published" \
    sh -c '[ "$1" -gt 0 ] && [ "$2" -gt "$1" ] && [ "$3" = 0 ]' _ "$(rm_at '^GET /releases/11 auth=yes$')" "$(rm_at '^DELETE /releases/11 auth=yes$')" "$(rm_at '^PATCH ')"
check "release mode, upload fails: update.json in main unchanged" [ "$(git --git-dir "$RS/forge.git" rev-parse main)" = "$RBASE" ]

if [ -n "$RM_CHANGELOG" ]; then
    rm_setup nolog nolog && rm_run nolog; rc=$?
    check "release mode, changelog missing from the dispatched commit: refused before any draft" \
        sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && grep -q "changelog .* is not in" "$2" && [ "$3" = 0 ]' _ "$rc" "$RM/nolog.out" "$(rm_at '^POST ')"
fi

# release notes: the release body carries, after a blank line, the section of the repo's real CHANGELOG.md
# headed "... after <V>", V the version main's update.json names (the newest such heading here)
if [ -n "$RM_CHANGELOG" ]; then
    rm_v="$(sed -nE 's/^#{2,6} .* after ([^ ]+)[ \t]*$/\1/p' "$ROOT/$RM_CHANGELOG" | sed -n 1p)"
    rm_section="$(python3 -I -c 'import re, sys
out = None
for line in open(sys.argv[1], encoding="utf-8").read().splitlines():
    if out is None:
        if re.fullmatch(r"#{2,6} .* after " + re.escape(sys.argv[2]) + r"[ \t]*", line): out = [line]
    elif re.match(r"#{1,6} |---[ \t]*$", line): break
    else: out.append(line)
print("\n".join(out or []).strip())' "$ROOT/$RM_CHANGELOG" "$rm_v")"
    rm_setup notes "" "${rm_v:-none}" && rm_run notes; rc=$?
    check "release mode, changelog has a section after the live version: the release body carries it after a blank line" \
        sh -c '[ "$1" = 0 ] && [ -n "$2" ] && [ -n "$3" ] && case "$4" in *"
versionCode 400"*"

$3") exit 0 ;; *) exit 1 ;; esac' _ "$rc" "$rm_v" "$rm_section" "$(jget body < "$RS/draft.json" 2>/dev/null)"
fi

# a commit lands on main between the release's fetch and its push: the release is already published, so
# the update.json commit is made again on the new tip and pushed, a bounded number of times
rm_setup race1 && rm_run race1 race1; rc=$?
check "release mode, main moves before the first update.json push: published and exits 0" [ "$rc" = 0 ]
check "release mode, main moves before the first update.json push: update.json commit sits on the foreign commit, which is kept" \
    sh -c '[ "$(git --git-dir "$1" log -1 --format=%s main^)" = "foreign 1" ] && [ "$(git --git-dir "$1" rev-parse main^^)" = "$2" ] &&
        git --git-dir "$1" cat-file -e main:foreign-1.txt && [ "$(git --git-dir "$1" log -1 --format=%s main)" = "update.json: 1.400-ci7 (versionCode 400)" ]' \
    _ "$RS/forge.git" "$RBASE"
check "release mode, main moves before the first update.json push: pushed twice, feed checked after the second" \
    sh -c '[ "$(cat "$1")" = 2 ] && [ "$2" -gt 0 ] && [ "$3" = 400 ]' _ "$RS/pushes" \
    "$(rm_at '^GET https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json auth=no$')" "$(rm_feed versionCode)"
rm_setup raceall && rm_run raceall raceall; rc=$?
check "release mode, main moves before every update.json push: stops after 3 pushes, naming the bound" \
    sh -c '[ "$1" != 0 ] && [ "$1" != 99 ] && [ "$(cat "$2")" = 3 ] && grep -q "push of update.json failed after 3 attempts" "$3"' \
    _ "$rc" "$RS/pushes" "$RM/raceall.out"
check "release mode, main moves before every update.json push: main keeps the foreign commits, no feed check" \
    sh -c '[ "$(git --git-dir "$1" log -1 --format=%s main)" = "foreign 3" ] && [ "$2" = 0 ]' \
    _ "$RS/forge.git" "$(rm_at '^GET https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json')"
# the first update.json push lands but its reply is lost: the next attempt finds main already carrying
# this release's update.json and ends the loop, instead of a second identical commit (git commit refuses
# an empty one, and set -e would end the release there without an error line or the feed check)
rm_setup lostreply && rm_run lostreply lostreply; rc=$?
check "release mode, the first update.json push lands but answers failure: exits 0, one update.json commit, feed checked" \
    sh -c '[ "$1" = 0 ] && [ "$(cat "$2")" = 1 ] && [ "$(git --git-dir "$3" rev-parse main^)" = "$4" ] &&
        [ "$(git --git-dir "$3" log -1 --format=%s main)" = "update.json: 1.400-ci7 (versionCode 400)" ] && [ "$5" -gt 0 ] && [ "$6" = 400 ]' \
    _ "$rc" "$RS/pushes" "$RS/forge.git" "$RBASE" \
    "$(rm_at '^GET https://forge.example.invalid/owner/FuseHide/raw/branch/main/.forgejo/update.json auth=no$')" "$(rm_feed versionCode)"

# .gitignore: upstream ignores /app/src/test/; the fork's tests live there, so a new test file must not be
# ignored (a test left out of a commit still passes in the worktree). Real: the repo's .gitignore in a
# scratch repo.
GI="$SCRATCH/gitignore"; mkdir -p "$GI"; cp "$ROOT/.gitignore" "$GI/.gitignore"; git -C "$GI" init -q
check "gitignore: a new test file under app/src/test/ is not ignored" \
    sh -c 'git -C "$1" -c core.excludesFile=/dev/null check-ignore app/src/test/cpp/new_test.cpp app/src/test/java/NewTest.kt >/dev/null; [ $? = 1 ]' _ "$GI"

# the installer: an unzip that fails half way (storage full) leaves a part of the file behind, and the
# install has to stop there. Real: customize.sh, verify.sh, util_functions.sh. unzip is a stand-in over a
# folder, because one that fails at a chosen file is needed.
IN="$SCRATCH/installer"; mkdir -p "$IN/zip/lib/arm64-v8a" "$IN/bin"
cp "$ROOT"/template/module/*.sh "$ROOT/template/module/module.prop" "$IN/zip/"
for f in skip_mount sepolicy.rule classes.dex classes2.dex lib/arm64-v8a/libfusehide.so lib/arm64-v8a/libzygisk.so; do
    echo "first half, second half of $f" > "$IN/zip/$f"
done
cat > "$IN/bin/unzip" <<'EOF'
#!/bin/sh
case "$1" in
-l) cd "$2" && find . -type f | sed 's|^\./|   30  2027-01-01 00:00   |'; exit ;;
-p) [ -f "$2/$3" ] || exit 11
    # Info-ZIP answers 0 when the write to stdout fails
    [ "$3" != "$BREAK" ] || { head -c 10 "$2/$3"; exit 0; }
    cat "$2/$3" ;;
*) [ -f "$2/$3" ] || exit 11
    mkdir -p "$5/$(dirname "$3")"
    [ "$3" != "$BREAK" ] || { head -c 10 "$2/$3" > "$5/$3"; exit 1; }
    cat "$2/$3" > "$5/$3" ;;
esac
EOF
chmod +x "$IN/bin/unzip"
in_run() { # <file the unpack breaks at>; 0 when the install reports success
    rm -rf "$IN/mod" "$IN/tmp"; mkdir -p "$IN/mod" "$IN/tmp"
    env -i PATH="$IN/bin:$PATH" BREAK="$1" ZIPFILE="$IN/zip" MODPATH="$IN/mod" TMPDIR="$IN/tmp" BOOTMODE=true \
        ARCH=arm64 API=34 sh -c 'ui_print() { echo "$1"; }; abort() { echo "abort: $1"; exit 1; }
            pm() { cat > /dev/null; }; wc() { echo 30; }; cat() { [ -d "$1" ] || command cat "$@"; }
            set_perm() { :; }; set_perm_recursive() { :; }; . "$1"' _ "$IN/zip/customize.sh" > "$IN/log" 2>&1
    grep -qx "FuseHide zygisk module installed" "$IN/log"
}
in_same() { cmp -s "$IN/zip/classes.dex" "$IN/mod/dex/injected.dex" && cmp -s "$IN/zip/classes2.dex" "$IN/mod/dex/injected2.dex" &&
    [ ! -e "$IN/mod/dex/injected3.dex" ] && cmp -s "$IN/zip/lib/arm64-v8a/libzygisk.so" "$IN/mod/zygisk/arm64-v8a.so" &&
    cmp -s "$IN/zip/lib/arm64-v8a/libfusehide.so" "$IN/mod/lib/arm64-v8a/libfusehide.so"; }
in_run ""; rc=$?
check "installer: a whole unpack installs every dex file and library" sh -c '[ "$1" = 0 ] && [ "$2" = 0 ]' _ "$rc" "$(in_same; echo $?)"
for f in module.prop sepolicy.rule lib/arm64-v8a/libfusehide.so lib/arm64-v8a/libzygisk.so classes.dex classes2.dex; do
    in_run "$f"; rc=$?
    check "installer: an unpack that breaks at $f stops the install and names the file" \
        sh -c '[ "$1" != 0 ] && grep -q "Unable to extract $2" "$3"' _ "$rc" "$f" "$IN/log"
done

echo "passed $PASS failed $FAIL skipped $SKIP"
[ "$FAIL" = 0 ]
