# Contributing

Thanks for helping. Bug reports, ideas and pull requests are all welcome.

## Reporting a bug

Open an [issue](https://github.com/Toranux/SuperPattern/issues) and include:

- the SuperPattern version, OS and host (e.g. *1.0.0, macOS 15, MPC Beats 3.x, AU*)
- plugin or standalone
- your **MIDI OUT / SYNC IN / To host** settings
- what you expected and what happened, plus a `.superpattern` file if possible

## Making changes

1. Fork and create a branch from `main`.
2. Build with tests:
   ```bash
   cmake -B build -DCMAKE_BUILD_TYPE=Release -DSP_BUILD_TESTS=ON -DSP_COPY_PLUGINS=OFF
   cmake --build build --parallel && ctest --test-dir build --output-on-failure
   ```
3. Keep to the code style (JUCE style: 4 spaces, a space before `(`, braces on new lines) and the threading rules in [docs/developers/architecture.md](docs/developers/architecture.md).
4. Add or update tests in `tests/EngineTests.cpp` for engine changes.
5. If the UI changed, re-render the screenshots (`SP_BUILD_SCREENSHOTS`, see [docs/developers/building.md](docs/developers/building.md)).
6. Update `CHANGELOG.md` under an *Unreleased* heading, and update the docs if behaviour changed.
7. Open a pull request. CI builds and tests on macOS, Windows and Linux.

## New device types

See [Adding a new device type](docs/developers/architecture.md#adding-a-new-device-type). Device `typeID`s are stored in user projects, so never rename an existing one.

## License

By contributing you agree that your contributions are licensed under the [AGPL-3.0](LICENSE).

SuperPattern is also published on the Mac App Store, which the AGPL alone doesn't allow. By opening a pull request you also agree that Toranux may distribute your contribution as part of SuperPattern under other terms, such as the App Store's. See [LICENSING.md](LICENSING.md).

## The AI control API must follow every change

SuperPattern can be controlled by AI assistants through `Source/Control/` (MCP is built in; see [docs/ai-control.md](docs/ai-control.md)). If your change adds, changes or removes anything a user can do, change the control API in the same pull request, update the guide text in `Source/Control/ControlGuide.cpp`, and add a test in `tests/ControlTests.cpp`. The control tests fail when a setting has no description or a device is missing from the guide.
