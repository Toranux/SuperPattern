# Building SuperPattern

SuperPattern is a CMake project built on **JUCE 8**. CMake downloads JUCE (tag `8.0.9`) automatically the first time you configure.

## Requirements

| OS | Needs |
|---|---|
| macOS 11+ | Xcode or Command Line Tools (`xcode-select --install`), CMake ≥ 3.22 (`brew install cmake`) |
| Windows 10/11 | Visual Studio 2022 with *Desktop development with C++*, CMake ≥ 3.22 (included with VS) |
| Linux | GCC ≥ 11 or Clang ≥ 14, CMake ≥ 3.22, Ninja (optional) and the packages below |

Linux packages (Debian/Ubuntu):
```bash
sudo apt install build-essential cmake ninja-build git \
  libasound2-dev libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev \
  libxcomposite-dev libfreetype-dev libfontconfig1-dev libgl1-mesa-dev xvfb
```

## Quick build

### macOS
```bash
./build_mac.sh            # Release, installs AU + VST3 into ~/Library/Audio/Plug-Ins
```

### Any platform
```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Results are in `build/SuperPattern_artefacts/Release/`:

| Folder | Contents |
|---|---|
| `AU/` | `SuperPattern.component` (macOS) |
| `VST3/` | `SuperPattern.vst3` |
| `Standalone/` | `SuperPattern.app` / `SuperPattern.exe` / `SuperPattern` |

By default (`SP_COPY_PLUGINS=ON`) the plugins are also copied into your user plug-in folders. On Windows that folder is under `C:\Program Files`, so either run the build from an administrator prompt or pass `-DSP_COPY_PLUGINS=OFF` and copy the plugins yourself.

## CMake options

| Option | Default | Meaning |
|---|---|---|
| `SP_COPY_PLUGINS` | `ON` | Install the plugins into the user's plug-in folders after building |
| `SP_BUILD_TESTS` | `OFF` | Build `SuperPatternTests` and register it with CTest |
| `SP_BUILD_SCREENSHOTS` | `OFF` | Build `SuperPatternScreenshots`, which renders `docs/images` |
| `JUCE_PATH` | — | Use a local JUCE checkout instead of downloading it |
| `CMAKE_OSX_ARCHITECTURES` | host | `"arm64;x86_64"` for a universal macOS build |
| `CMAKE_OSX_DEPLOYMENT_TARGET` | — | `11.0` is used for releases |

## Tests

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DSP_BUILD_TESTS=ON -DSP_COPY_PLUGINS=OFF
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
# headless Linux: xvfb-run -a ctest --test-dir build --output-on-failure
```

The engine tests (`tests/EngineTests.cpp`) cover timing at 120 BPM, shuffle, flam, long notes, pattern changes on the bar, channels, bypass, RUN, PLAY ALL with SYNC off, hosts that don't report "playing", MIDI clock, rack add/remove/move, state save/restore, migration of old sessions, project files with the 20-item recent list, and MIDI export.

They use their own settings folder (`SUPERPATTERN_SETTINGS_DIR`), so your real recent-projects list isn't touched.

## Screenshots

```bash
cmake -B build -DSP_BUILD_SCREENSHOTS=ON -DSP_COPY_PLUGINS=OFF
cmake --build build --target SuperPatternScreenshots
./build/SuperPatternScreenshots docs/images        # Linux headless: xvfb-run -a …
```

This renders `main.png`, `toolbar.png`, `collapsed.png`, `steps-tie-flam.png` and `empty-rack.png` from demo content (`tools/RenderScreenshots.cpp`). Re-run it after UI changes.

## Website and docs

The website, [superpattern.toranux.com](https://superpattern.toranux.com), is built from this repository with [Material for MkDocs](https://squidfunk.github.io/mkdocs-material/):

| Path | What it is |
|---|---|
| `mkdocs.yml` | Site settings and the navigation (add new pages here) |
| `docs/` | Every page, in Markdown. `docs/guide/` has one page per device |
| `docs/assets/site.css` | The colours (the app's calm dark theme) and the home page layout |
| `site/overrides/home.html` | The home page |
| `site/overrides/main.html` | What every page adds to `<head>` (icon, link previews) |
| `site/requirements.txt` | The pinned MkDocs versions |

`docs/changelog.md` and `docs/credits.md` pull in `CHANGELOG.md` and `CREDITS.md`, so those stay the only copy. Link from `CHANGELOG.md` and `README.md` to pages with full `https://superpattern.toranux.com/…` URLs, so the links work on GitHub too.

```bash
python3 -m venv .venv && . .venv/bin/activate
pip install -r site/requirements.txt
mkdocs serve             # preview at http://127.0.0.1:8000, reloads on save
mkdocs build --strict    # what CI runs: a broken link fails the build
```

`.github/workflows/pages.yml` builds the site on every change to the docs (pushes and pull requests) and deploys it from `main`.

## Continuous integration & releases

`.github/workflows/build.yml` runs on every push, pull request and tag:

1. **Build** on macOS (universal arm64 + x86_64), Windows (x64) and Linux (x86-64).
2. **Test** with CTest (under `xvfb` on Linux).
3. **Package** each platform as a zip or tar.gz (plus a `.pkg` installer on macOS), uploaded as workflow artifacts.
4. **Release**: when the pushed ref is a tag `v*`, a GitHub Release is created with the packages and generated release notes.

### Making a release

1. Update `VERSION` in `CMakeLists.txt` (`project(SuperPattern VERSION x.y.z …)`) and add a section to `CHANGELOG.md`.
2. Commit, then tag and push:
   ```bash
   git tag v2.0.0
   git push origin main --tags
   ```
3. The workflow builds, tests and publishes **SuperPattern-2.0.0-macOS.pkg**, **-macOS.zip**, **-Windows.zip** and **-Linux.tar.gz** to the release. If the tag doesn't match the CMake version, or the macOS signing secrets are missing, the release job fails.

### Claude Desktop extension

`tools/package_claude.sh` builds `dist/SuperPattern.mcpb` (macOS, PROPOSED). Ship it beside the app (website download): double-clicking it installs SuperPattern's AI control in Claude Desktop. It only starts the installed app's `superpattern-mcp --mcp`, so it needs no update when the tools change, only when the bridge's path does.

- Claude Desktop checks the manifest strictly: `server.entry_point` is required (also for `"binary"`), `server` and `mcp_config` take no extra keys, and each `user_config` item needs `type`, `title` and `description`. No `npx @anthropic-ai/mcpb`: plain `zip` makes the file.
- Listing it in Anthropic's extension directory needs their review: check their current rules first.
- Windows and Linux need their own default path in `mcp_config.platform_overrides` before `platforms` lists them.

### macOS installer, signing and notarization

`packaging/macos/make_pkg.sh` turns the build artefacts into `SuperPattern-x.y.z-macOS.pkg` (AU, VST3 and the app, each optional in the installer) and a zip with the same files:

```bash
packaging/macos/make_pkg.sh build/SuperPattern_artefacts/Release 1.1.0 dist
```

Without signing variables it makes an ad-hoc signed, unsigned pkg for local testing. To make a release-quality package on your own Mac:

```bash
SP_SIGN_APP="Developer ID Application: Your Name (TEAMID)" \
SP_SIGN_INSTALLER="Developer ID Installer: Your Name (TEAMID)" \
SP_NOTARY_KEY=~/keys/AuthKey_ABC123.p8 SP_NOTARY_KEY_ID=ABC123 SP_NOTARY_ISSUER=<issuer-id> \
packaging/macos/make_pkg.sh build/SuperPattern_artefacts/Release 1.1.0 dist
```

The bundles are signed with the hardened runtime, the pkg is signed, notarized by Apple and stapled, so it installs without Gatekeeper warnings.

#### One-time setup for CI

1. In [developer.apple.com → Certificates](https://developer.apple.com/account/resources/certificates/list) create a **Developer ID Application** and a **Developer ID Installer** certificate (only the Account Holder can create them). Install both in Keychain Access.
2. In Keychain Access → *My Certificates*, export each one (certificate + private key) as a `.p12`, using the **same password** for both.
3. In [App Store Connect → Users and Access → Integrations → App Store Connect API](https://appstoreconnect.apple.com/access/integrations/api), create a **Team key** with the **Developer** role. Download the `.p8` file (you can download it only once) and note its **Key ID** and the **Issuer ID** shown above the list. No Apple ID password is involved, and you can revoke the key there at any time.
4. In GitHub → *Settings → Secrets and variables → Actions*, add:

| Secret | Value |
|---|---|
| `MACOS_CERT_APP_P12` | `base64 -i DeveloperIDApplication.p12 \| pbcopy`, then paste |
| `MACOS_CERT_INSTALLER_P12` | `base64 -i DeveloperIDInstaller.p12 \| pbcopy`, then paste |
| `MACOS_CERT_PASSWORD` | the password you chose when exporting the `.p12` files |
| `APPLE_API_KEY_P8` | the whole text of the `.p8` file (`cat AuthKey_ABC123.p8 \| pbcopy`) |
| `APPLE_API_KEY_ID` | the Key ID |
| `APPLE_API_ISSUER_ID` | the Issuer ID |

Builds without these secrets (forks, pull requests from forks) still produce an unsigned pkg. Tag builds fail without them.

Windows binaries are not code-signed.

### Mac App Store build

The App Store version is the **Standalone app with the AUv3 inside**, sandboxed (no AU v2 / VST3, macOS 12+). It needs the Xcode generator:

```bash
cmake -G Xcode -B build-appstore -DSP_APP_STORE=ON -DSP_COPY_PLUGINS=OFF
cmake --build build-appstore --config Release --target SuperPattern_Standalone
```

`packaging/appstore/make_appstore.sh <build number> <out dir> [build|validate|upload]` builds it, signs the AUv3 and the app with the entitlements in `packaging/appstore/entitlements.plist` and the provisioning profiles, wraps it in a signed `.pkg` and, with `validate` or `upload`, sends it to App Store Connect (`xcrun altool`, API key). The environment variables it needs are listed at the top of the script.

| Bundle | Bundle ID | Profile |
|---|---|---|
| App | `com.toranux.superpattern` | Mac App Store profile for that App ID |
| AUv3 | `com.toranux.superpattern.superpatternAUv3` (named by JUCE) | Mac App Store profile for that App ID |

In CI the **Mac App Store** job runs on `v*` tags and uploads the build (build number = workflow run number). A manual run of the workflow only validates. Submitting the build for review stays a manual step in App Store Connect.

Extra secrets for this job (besides `MACOS_CERT_PASSWORD` and the `APPLE_API_*` key above):

| Secret | Value |
|---|---|
| `MAS_CERT_APP_P12` | base64 of the **Apple Distribution** certificate + key (`.p12`, same password) |
| `MAS_CERT_INSTALLER_P12` | base64 of the **Mac Installer Distribution** certificate + key |
| `MAS_PROFILE_APP` | base64 of the app's Mac App Store provisioning profile |
| `MAS_PROFILE_AUV3` | base64 of the AUv3's Mac App Store provisioning profile |

Certificates and profiles expire after a year; renew them in the developer portal and update the secrets.
