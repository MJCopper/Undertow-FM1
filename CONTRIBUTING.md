# Contributing to Undertow

This repository develops Undertow. Report product behavior here; the original authors and component licenses are recorded in [LICENSING.md](LICENSING.md).

| What | Where |
|---|---|
| A bug you can reproduce | [Issues](https://github.com/MJCopper/Undertow-FM1/issues/new/choose): one issue per bug |
| A feature idea, a question | [Issues](https://github.com/MJCopper/Undertow-FM1/issues/new): say in the title which it is |

## Reporting a bug

Please include the Undertow version (hold HOME > ABOUT), your computer's OS and browser if the editor or installer
is involved, the steps to reproduce it, what you expected and what happened. A photo or a short video helps.

## Pull requests

Pull requests are welcome, including AI-assisted ones, with the same bar for all:

- keep it small and focused on one thing;
- make sure you understand the change and can explain it;
- follow [DESIGN.md](DESIGN.md): it says how every screen and control behaves; change it first if your change
  changes a rule;
- test it on a real FM-1;
- run `tests/run_tests.sh` (see [BUILDING.md](BUILDING.md)): every host test passes;
- new files carry the `SPDX-License-Identifier: GPL-3.0-only` header; mark changes to Undertow's files (Undertow);
- bring in only code whose licence allows it (GPL-3.0-compatible, credited in [LICENSING.md](LICENSING.md)).

By contributing you agree that your contribution is licensed under GPL-3.0-only.
