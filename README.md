# Yield Point
Original soft-body driving and crash game for Meta Quest 3 (C++, OpenXR, OpenGL ES). No third-party game code or assets.

**Install:** enable developer mode on the headset, connect USB, accept the prompt in the headset, then `adb install -r build/YieldPoint.apk`. It appears under Unknown Sources.

**Controls:** right trigger throttle, left trigger brake then reverse, left stick steer, X handbrake, Y headlights, A mend and reset the car (or restart the test or mission), B change view, right stick click slow motion, menu button pause. Settings has a hands-on-wheel steering mode.

**Play:** eight missions pay coins, better medals pay more. The dealership sells five more cars. Swap between owned cars in the garage or from the pause menu. The day lasts 24 minutes; the garage and settings can fix the time instead.

**Damage:** every contact from a brush upwards is logged with place, force and energy, and marks the paint where it happened. Harder hits bend the body, tear panels off and damage 15 parts (engine, radiator, gearbox, steering, suspension, lamps and so on) that change how the car drives. The pause menu shows all of it.

**Models:** cars, cabins, buildings and trees are built by Python scripts in `art/` that run inside Blender 5.3. `sh tools/blend.sh 0 1 2 3 4 5` rebuilds the cars; `blender -b --factory-startup -P art/props.py` rebuilds the map pieces. They also save `.blend` files to open and look at; edits made there by hand are not read back. The ground and the road's route come from `src/world.h`.

**Build:** `build_win.cmd` (desktop preview), `build/preview.exe bake` (after any change to models, materials or the body lattice), `sh build_quest.sh` (APK), `build_win.cmd test` then `sh tools/test.sh` (physics checks), `build/preview.exe check` (missions, coins, saves), `python tools/check_es_shaders.py` (headset shader check).

**Profile on the headset:** `adb shell setprop debug.yieldpoint.autotest 1`, start the app, then `adb logcat -s YieldPoint` prints frame rate, missed frames, CPU and physics time once a second while it loops the crash tests.

**If it will not open:** copy `Android/data/com.yieldpoint.vr/files/log.txt` off the headset. It records start-up steps, and the signal and address of any crash.

**Licences:** OpenXR loader and Roboto are Apache 2.0. `android/debug.keystore` is a sideload key only.
