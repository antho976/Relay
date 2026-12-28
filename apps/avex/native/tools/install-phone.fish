#!/usr/bin/env fish
# Build Avex RS on this PC and put it on the phone plugged in, over the one there, data kept.
#
#   fish tools/install-phone.fish [--backed-up]
#
# It never uninstalls. Before it installs it copies the phone's training data to
# ~/avex-backups, and it stops, saying why, when the copy fails or when the app on the phone was
# signed on another machine (Android then refuses the update, and only an uninstall, which wipes
# the data, would get past it). --backed-up skips the copy: for a build whose data this PC cannot
# read, once you have saved Settings, Your data, Export, Full backup.

set PKG com.quietsoftware.avex.rs
set HERE (path resolve (dirname (status filename))/..)
set SDK (test -n "$ANDROID_HOME"; and echo $ANDROID_HOME; or echo ~/Android/Sdk)
set APK $HERE/android/app/build/outputs/apk/debug/app-debug.apk

function stop
    echo "Stopped: $argv" >&2
    exit 1
end

set -gx PATH $SDK/platform-tools $PATH
command -q adb; or stop "adb was not found under $SDK/platform-tools."
set PHONES (adb devices | string match -r '^\S+(?=\tdevice$)')
switch (count $PHONES)
    case 0
        stop "no phone answers. Plug it in, turn on USB debugging and allow this PC on the phone."
    case 1
    case '*'
        stop "more than one device is connected ($PHONES). Leave only the phone."
end

echo "1 of 4  Building the app"
bash $HERE/tools/build-lib.sh; or stop "the library did not build."
fish -c "cd $HERE/android; and ./gradlew -q :app:assembleDebug"; or stop "the APK did not build."
test -f $APK; or stop "no APK at $APK."

set INSTALLED (adb shell pm path $PKG | string replace -r '^package:' '' | string trim)
if test -n "$INSTALLED"
    set SIGNER (path sort $SDK/build-tools/*/apksigner)[-1]
    test -x "$SIGNER"; or stop "apksigner was not found under $SDK/build-tools."
    set TMP (mktemp -d)

    echo "2 of 4  Checking that it can update the app on the phone"
    adb pull $INSTALLED[1] $TMP/on-phone.apk >/dev/null 2>&1; or stop "the installed app could not be read."
    set NEW ($SIGNER verify --print-certs $APK | string match -r 'SHA-256 digest: \w+')[1]
    set OLD ($SIGNER verify --print-certs $TMP/on-phone.apk | string match -r 'SHA-256 digest: \w+')[1]
    test -n "$NEW" -a "$NEW" = "$OLD"; or stop "the app on the phone was signed on another machine, so Android would refuse this one. Nothing was changed."

    if contains -- --backed-up $argv
        echo "3 of 4  Not copying your data: you said you have a backup"
    else
        echo "3 of 4  Copying your training data to this PC"
        set ADVICE "In the app, save Settings, Your data, Export, Full backup, then run this again with --backed-up. Nothing was changed."
        set BACKUP ~/avex-backups/(date +%Y-%m-%d-%H%M)
        mkdir -p $BACKUP
        adb shell am force-stop $PKG
        adb exec-out run-as $PKG tar -C files -cf - . >$BACKUP/files.tar
        tar -tf $BACKUP/files.tar 2>/dev/null | string match -q '*avex.db'; or stop "your data could not be copied. $ADVICE"
        echo "        $BACKUP/files.tar"
    end
else
    echo "2 of 4  Avex RS is not on the phone yet: nothing to check"
    echo "3 of 4  Nothing to copy. On its first page, \"Bring it all in\" takes your old Avex backup"
end

echo "4 of 4  Installing"
adb install -r $APK; or stop "Android refused it. What was on the phone is still there."
adb shell monkey -p $PKG -c android.intent.category.LAUNCHER 1 >/dev/null 2>&1
echo "Done. Avex RS is open on the phone."
