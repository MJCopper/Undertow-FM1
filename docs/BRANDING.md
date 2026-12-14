# Undertow branding

The product name is **Undertow**. Use `UNDERTOW_` for firmware build options,
`undertow` for filenames, generated tables, firmware packages and WebAssembly
modules, and `Undertow` for JavaScript namespaces. The source entry point is
`firmware/src/undertow.c`; the installable package is `build/undertow.fwsc`.
The website master artwork is `UndertowLogo.png`. The boot screen uses
`UndertowLogoFirmware.png`: a 240 × 240 PNG with black background and artwork
inside the central 240 × 138 area (rows 51–188). It is stored as compressed
pixels at native resolution, with sixteen colours including shaded edges.
Regenerate just the firmware artwork with:

```sh
python3 -c "from tools.make_logo import firmware; firmware()"
```

New portable files use `undertow-project`, `undertow-backup`,
`undertow-library` and `undertow-patch`. Importers also accept their previous
archive tags, with the same checksums and validation. Project binary magic,
MIDI manufacturer/command IDs and device package identities are unchanged.

Some existing identifiers deliberately remain stable: the update-loader
signature, browser database and preference keys, plugin IDs and legacy USB
port-name matches. These let existing devices update, preserve saved patches,
and keep DAW sessions connected. They are compatibility details, not branding.

Legal notices and the original authors' credits retain their factual upstream
names. Repository URLs and the currently deployed branch remain the real
addresses; a source rebrand does not rename a GitHub repository, a branch or a
hosted site. Licensing and authorship are recorded in `LICENSING.md`.

Check source branding and generated filenames with:

```sh
python3 tools/check_branding.py --build
```

Historical build caches should be archived outside the repository rather than
renamed as current firmware. Keep the `build/projects/` groove files when
creating a clean build directory.
