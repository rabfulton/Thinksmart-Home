# Pages and applications

Open **Settings → Pages & modules**. Changes remain a draft until **Apply &
restart**, which saves them and restarts the dashboard, stopping playback and
conversation. **Cancel changes** discards the draft. SSH stays available.

## Add, move and remove

1. **Add application** lists inactive apps. Choose one and complete its setup.
2. Choose **Widget**, **Full page** or **Open on request**, where supported.
3. For a widget, select an existing page with space or create a new page.
   Each widget page holds up to six cards. A full-page app gets its own page.
4. Apply the changes.

**Placement** moves an active app or changes its view. **Remove application**
disables selected apps and removes their placements, keeping credentials and
saved data. Shared Music cards remain while either provider uses them.

**Pages** changes names, page order and card order. Removing a placement there
leaves the app enabled for opening on request. Home remains, even when empty;
up to 24 pages are supported. Page swipes are circular; News scrolls vertically.

## Open on request

Ask Sheila to open an enabled app, such as **“Open chess”**. It opens the existing
page or a temporary expanded view without adding a placement or enabling a
module. Back returns to the previous page; Recipes uses a horizontal swipe.
Opening an app does not reset its game, start playback or generate paid content.
Add disabled apps in Settings before asking to open them.

## Saved layout

Deployment defaults remain in `/etc/thinksmart/device.json`. On-device module
choices and placements are saved together in:

`/var/lib/thinksmart-home/.config/ThinkSmart/Home/dashboard.json`

This versioned JSON contains no credentials. An example:

```json
{
  "version": 1,
  "modules": {"news": true, "chess": true},
  "pages": [
    {"id": "home", "title": "Home", "kind": "widgets", "widgets": ["weather", "radio"]},
    {"id": "news", "title": "News", "kind": "module", "module": "news"},
    {"id": "chess", "title": "Chess", "kind": "module", "module": "chess"}
  ]
}
```

Page IDs are stable; titles are editable. Only registered view IDs are accepted.
Keep the file on upgrades. Invalid configuration is preserved and recovery stops
optional modules rather than enabling them unexpectedly; use the editor or SSH
to restore the wanted layout.

Moving or hiding a widget does not disable its service. Disabling a module stops
its activity and removes its AI tools/instructions; saved schedules remain but
cannot execute disabled actions. Runtime disabling does not strip compiled code.

To implement a new module, use [Module development](MODULE-DEVELOPMENT.md).
For prompt files and private settings, see [Configuration](CONFIGURATION.md).
