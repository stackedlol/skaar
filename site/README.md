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
| `surf` | the surf installer behind `curl -fsSL https://skaar.lol/surf \| sh` |
| `mark.png`, `icon.png`, `favicon.svg` | copies of `misc/skaar/skaar-mark.png`, `misc/skaar/skaar.png` and the braille-eye favicon |

Copy rule: no trademarked game names on the page (see CLAUDE.md).
