# Bugdom 2 Changelog

## v4.1.0 (NOT RELEASED YET)

- New Android, iOS and Apple TV versions. Android runs on phones, tablets, Chromebooks and Android TV; iOS on iPhone and iPad (OpenGL ES over ANGLE's Metal backend, with 120 Hz on ProMotion screens); Apple TV with a game controller.
- Touch controls for phones, tablets and touchscreen computers, drawn in the game's leaf-icon style: a movement stick (fixed, or following your thumb), Jump, Kick, Pickup/Drop and Buddy Bug buttons, a camera toggle, and a pause button. Drag on open ground to turn the camera. Tunnels show only the stick and pause, and the balsa plane gets Fire and Bomb. In menus, tap what you want, and a Back button appears when a menu can go back. The overlay only appears when a touchscreen is touched, and keyboard, mouse or gamepad input hides it again. Settings > Touch Controls sets the overlay, stick style, camera swipe, opacity and size (in all seven languages).
- Gameplay pauses automatically when a phone or tablet sends the game to the background.
- New renderer on OpenGL ES 3.0 (mobile, and optionally Linux) and OpenGL 3.3 core (desktop; 4.1 on macOS). The original fixed-function renderer is still available with `-DB2_LEGACY_GL=ON`.
- Settings, high scores and saved games are written to a temporary file and then swapped in, so a crash can't leave them half-written. On Apple TV they are kept in the system's persistent app storage.
- Linux packages: .deb, .rpm, Arch and Flatpak, alongside the AppImage.
- Fix an out-of-bounds read in the tunnel levels when no water or scrape sound was playing.
- Ported to SDL 3
- **NOTE:** The Mac version now requires macOS 10.13.
- Developers: `--level N --smoke-test-frames F` boots straight into a level and runs a fixed number of frames headlessly (with `--smoke-fixed-fps` and `--smoke-seed` for repeatable runs, and `B2_SMOKE_FRAME_DUMP` / `B2_SMOKE_TOUCH_PREVIEW` for screenshots).

## v4.0.0 (October 8, 2023)

Initial release of the modern version.

- Cross-platform support
- Widescreen support
- Improved mouse and controller support
- Seamless terrain texturing
- Minor gameplay bugfixes

---

## v3.1.1 (2010)

Last PowerPC/Intel32 version by Pangea
