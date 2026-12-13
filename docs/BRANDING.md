# Undertow branding

The product name is **Undertow**. Use `UNDERTOW_` for firmware build options,
`undertow` for filenames, generated tables, firmware packages and WebAssembly
modules, and `Undertow` for JavaScript namespaces. The source entry point is
`firmware/src/undertow.c`; the installable package is `build/undertow.fwsc`.
The master artwork is `UndertowLogo.png`.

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
