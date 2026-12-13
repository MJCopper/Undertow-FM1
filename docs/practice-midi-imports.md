# Offline MIDI sources for built-in Practice songs

User-uploaded Practice songs and the web Practice converter are removed. Practice
uses only the 36 songs embedded in the application. No USB lesson-management or
upload tool remains.

`tools/prepare_practice_pop.mjs` and `tools/practice-pop.json` retain the source audit
and reproducible conversion plans for supplied MIDI used to prepare built-in scores.
The offline codec is `tools/practice_format.mjs`. Generated score files are build
inputs, not device-uploadable user content. See [the song catalogue](practice-songs.md)
and [the built-in notation format](practice-format.md).
