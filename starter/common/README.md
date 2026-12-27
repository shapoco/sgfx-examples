# Files shared by the starters and the demos

The master copies of what is identical in every starter:

- `app/app.hpp`: the application interface. `app/pointer_events.hpp`: an optional
  helper that turns the pointer state into down / move / up events.
- `app/app.cpp`: the sample application (starters only; a demo has its own).
- `LICENSE`: the license, so that a copied starter carries it (starters only; the
  `LICENSE` of the repository is a copy too).
- `host/main.cpp`, `preview.sh`: the preview on the PC.
- `web/`: the application as a web page (`main.cpp`, `web.mk`, `viewer.js`,
  `index.html`, and `check.js`, which runs the page's module in Node.js).

A starter is self-contained and does not refer to this directory: `../sync.sh` copies
these files into each starter and into each demo (`../../demo/<name>/`), and
`../sync.sh --check` tells whether any copy differs. `docs/viewer.js` of the
repository is a copy too.

Change these files here, then run `../sync.sh`.
