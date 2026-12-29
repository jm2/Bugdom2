<p align="center" width="100%"><img src="logo.webp" height=128 alt="Bugdom 2"></p>

# Bugdom 2

This is a port of Pangea Software’s 2002 game **Bugdom 2** (the sequel to [Bugdom](https://github.com/jorio/Bugdom)) to modern operating systems, made under permission from Pangea Software, Inc.

**Download current builds from this fork:** https://github.com/jm2/Bugdom2/releases

![Bugdom 2 scene: Skip and Sam](illustration.webp)

## About this fork

This repository builds on [Iliyas Jorio’s modern source port](https://github.com/jorio/Bugdom2), following the same approach as [this fork of Cro-Mag Rally](https://github.com/jm2/CroMagRally). In addition to Windows, macOS and Linux, it maintains:

- **Android** (phones, tablets, Chromebooks and Android TV)
- **iOS and iPadOS** (rendered through ANGLE’s Metal backend, with 120 Hz on ProMotion screens)
- **Apple TV** (with a game controller)
- Linux **.deb**, **.rpm**, **Arch** and **Flatpak** packages alongside the AppImage

All platforms share a shader-based renderer on OpenGL ES 3.0 / OpenGL 3.3 core that draws the same frames as the original fixed-function renderer.

### Touch controls

On phones, tablets and touchscreen computers, an overlay drawn in the game’s own leaf-icon style appears as soon as you touch the screen, and hides again when you use a keyboard, mouse or gamepad:

- A movement stick on the left. It can stay fixed or follow your thumb.
- **Jump**, **Kick**, **Pickup/Drop** and **Buddy Bug** buttons on the right (the Buddy button only shows once you have Buddy Bugs), plus a camera button and a pause button.
- Drag on open ground to turn the camera.
- In the tunnels only the stick and pause button are shown; the balsa plane gets **Fire** and **Bomb** buttons.
- In menus, tap what you want; a **Back** button appears whenever the menu can go back.

**Settings > Touch Controls** lets you turn the overlay off, pick the stick style, toggle camera swiping, and change the overlay’s opacity and size. When a phone or tablet sends the game to the background, gameplay pauses.

### System requirements

- **Windows / Linux:** a GPU and driver supporting OpenGL 3.3 core
- **macOS:** OpenGL 4.1 core
- **Android:** Android 7.0 (API 24) or later with OpenGL ES 3.0
- **iOS / iPadOS / tvOS:** version 13.0 or later

The iOS and Apple TV builds are unsigned and must be re-signed (for example with AltStore, Sideloadly or Xcode) before they can be installed.

## Documentation

- Original instruction manual:
  [English](Instructions/Instructions-EN.pdf) -
  [Dutch](Instructions/Instructions-NL.pdf) -
  [French](Instructions/Instructions-FR.pdf) -
  [German](Instructions/Instructions-DE.pdf) -
  [Italian](Instructions/Instructions-IT.pdf) -
  [Japanese](Instructions/Instructions-JA.pdf) -
  [Spanish](Instructions/Instructions-ES.pdf) -
  [Swedish](Instructions/Instructions-SV.pdf)
- [BUILD](BUILD.md) - How to build the game from source, including the mobile versions
- [CHANGELOG](CHANGELOG.md) - Bugdom 2 version history
- [LICENSE](LICENSE.md) (CC-BY-NC-SA 4.0)
- [THIRD-PARTY LICENSES](THIRD-PARTY-LICENSES.md) - Notices for bundled libraries and data
- [SECRETS](SECRETS.md) - Cheat codes, etc.

## Legal info

Bugdom 2 © 2002 Pangea Software, Inc. Bugdom is a registered trademark of Pangea Software, Inc. The [original modern port](https://github.com/jorio/Bugdom2) was made and re-released by Iliyas Jorio under permission from Pangea Software, Inc.; this fork is a derivative of that port.

The game and port are licensed under [CC-BY-NC SA 4.0](LICENSE.md). Bundled third-party components retain their own licenses.

## More Pangea stuff!

Check out Iliyas Jorio’s ports of other Pangea classics:
- [Billy Frontier](https://github.com/jorio/BillyFrontier)
- [Bugdom 1](https://github.com/jorio/Bugdom)
- [Bugdom 2](https://github.com/jorio/Bugdom2)
- [Cro-Mag Rally](https://github.com/jorio/CroMagRally)
- [Mighty Mike (Power Pete)](https://github.com/jorio/MightyMike)
- [Nanosaur 1](https://github.com/jorio/Nanosaur)
- [Nanosaur 2](https://github.com/jorio/Nanosaur2)
- [Otto Matic](https://github.com/jorio/OttoMatic)

All of Iliyas’s ports are free of charge! If you’d like to support the development of Pangea game ports, feel free to visit https://jorio.itch.io and name your own price for any of the games there. Much appreciated! 😊
