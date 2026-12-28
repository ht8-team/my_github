#!/usr/bin/env bash
set -euo pipefail
sdk="$ANDROID_HOME/cmdline-tools/latest/bin"
export PATH="$ANDROID_HOME/platform-tools:$PATH"
image="system-images;android-34;google_apis;x86_64"
sudo chmod 666 /dev/kvm
"$sdk/sdkmanager" "platform-tools" "emulator" "$image"
export ANDROID_USER_HOME="$HOME/.android"
export ANDROID_AVD_HOME="$ANDROID_USER_HOME/avd"
mkdir -p "$ANDROID_AVD_HOME"
echo no | "$sdk/avdmanager" create avd --force -n checks -k "$image" --device pixel_5 --path "$ANDROID_AVD_HOME/checks.avd"
test -f "$ANDROID_AVD_HOME/checks.avd/config.ini"
printf 'avd.ini.encoding=UTF-8\npath=%s/checks.avd\ntarget=android-34\n' "$ANDROID_AVD_HOME" > "$ANDROID_AVD_HOME/checks.ini"
"$ANDROID_HOME/emulator/emulator" -list-avds | grep -x checks
"$ANDROID_HOME/emulator/emulator" -avd checks -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader > /tmp/emulator.log 2>&1 &
trap 'adb emu kill || true; tail -40 /tmp/emulator.log' EXIT
pid=$!
sleep 5
kill -0 "$pid"
timeout 120 adb wait-for-device
timeout 240 bash -c 'until adb shell getprop sys.boot_completed | grep -q 1; do sleep 3; done'
adb shell input keyevent 82
adb install -t android/app/build/outputs/apk/debug/app-debug.apk
adb install -t android/app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk
# Feed the exact Windows-produced bytes to the disposable debug app.
adb shell -T 'run-as team.ht8.mygithub sh -c "mkdir -p files && cat > files/windows-sample.zip"' < windows-sample.zip
mkdir -p android-screens
for shape in phone tablet; do
  if [[ "$shape" == phone ]]; then
    adb shell cmd uimode night no
    adb shell wm size 800x1600
  else
    adb shell cmd uimode night yes
    adb shell wm size 1920x1200
  fi
  adb shell wm density 320
  sleep 4
  timeout 90 adb shell am instrument -w -e shape "$shape" team.ht8.mygithub.test/team.ht8.mygithub.DeviceChecks | tee /tmp/result
  grep -q "PASS-$shape" /tmp/result || { adb logcat -b crash -d; exit 1; }
  adb exec-out run-as team.ht8.mygithub cat "files/home-$shape.png" > "android-screens/home-$shape.png"
  file "android-screens/home-$shape.png" | grep 'PNG image'
done
