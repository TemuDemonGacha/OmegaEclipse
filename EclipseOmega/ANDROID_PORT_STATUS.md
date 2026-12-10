# Omega Eclipse — Android ImGui port preview

This package is a first-pass source adaptation of the supplied Eclipse Menu repository.

## Changes included

- Android now defaults to the ImGui renderer and the Panel layout, while desktop defaults remain unchanged and iOS keeps the Cocos renderer default.
- The Android floating button loads the repository's `logo.png` sprite instead of `ECLIPSE-android.png`.
- The floating button is enabled in gameplay by default on a fresh Omega Eclipse installation; its existing drag, position persistence, fade and press animations are retained.
- The Panel layout uses a near-fullscreen responsive window and wider touch targets on Android. Desktop sizing and navigation dimensions remain on their original path.
- The mod metadata uses the provisional ID `omega.eclipse` and display name `Omega Eclipse`.
- Original project license and attribution files are retained.

## Important validation note

This is source code, not a compiled Android `.geode` package or APK. A build was not performed because the Geode SDK/Android NDK build environment is not available in this workspace. The Android ImGui backend and all runtime interactions still need to be compiled and tested on Geometry Dash Android 2.2091 with Geode 6.1.0 before treating this as a finished port.

## Build environment

Configure with CMake after installing the matching Geode SDK and Android toolchain, and set `GEODE_SDK` to the SDK directory. Follow the Geode SDK's Android build instructions for the target ABI.
