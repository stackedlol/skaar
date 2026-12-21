# skaar.lol

The landing page. Static, no build step, no dependencies. Plan and file claims: [docs/plan-SITE.md](../docs/plan-SITE.md).

```sh
node site/dev.mjs        # http://localhost:5173, reloads on save (PORT=8080 to change)
```

`public/` is the whole site and the deploy root:

| File | |
|---|---|
| `index.html`, `style.css` | the page: the mark, one list, the install line, links |
| `lab.js` | the background: a small software renderer in ordered dither with four specimens (aim, move, tac, surf). Hover or tap a line, click the scene, press 1–4, or open `/#aim`, `/#move`, `/#tac`, `/#surf` |
| `surf` | the macOS / Linux surf installer behind `curl -fsSL https://skaar.lol/surf \| sh` |
| `surf.ps1` | the Windows one behind `irm https://skaar.lol/surf.ps1 \| iex` (the page shows it to Windows visitors) |
| `mark.png`, `icon.png`, `favicon.ico` | copies of `misc/skaar/skaar-mark.png`, `misc/skaar/skaar.png` and `misc/skaar/skaar.ico` |
| `og.png` | the link preview (1200×630): a frame of the movement lab at `/#move` with only the mark showing, 110px tall, as an 8-bit PNG |

Copy rule: no trademarked game names on the page (see CLAUDE.md).
