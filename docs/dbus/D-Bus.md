# D-Bus Control
The colors of the panel can be changed over D-Bus. Changes apply immediately, and are saved into `~/.config/marcus.husky.panel/theme.conf`, so they last.

All the colors are generated from one accent color with [Material Color Utilities](https://github.com/material-foundation/material-color-utilities). The shades are adjusted for contrast, so the resulting primary color is usually similar to the accent color, but not the same.

## D-Bus Address
- **Session bus service**: `cc.charofstring.HuskyPanel`
- **Object path**: `/cc/charofstring/HuskyPanel/Theme`
- **Interface**: `cc.charofstring.HuskyPanel.Theme`

## Members & Signatures
| Member | Signature | Description |
| --- | --- | --- |
| `SetAccentColor` | `s` | `#rrggbb`, a color name, or empty `""` to follow flake-personalization-manager (or the system highlight color when it is not available) |
| `SetSchemeType` | `s` | One of `ListSchemeTypes`: `tonal-spot`, `content`, `vibrant`, `expressive`, `fidelity`, `fruit-salad`, `monochrome`, `neutral`, `rainbow` |
| `Reset` | | Clear the local overrides: follow flake-personalization-manager when available, otherwise the system highlight color and `tonal-spot` |
| `GetColors` | `→ a{ss}` | Every color in use, e.g. `primary` → `#rrggbb` (`#aarrggbb` for translucent ones) |
| `ListSchemeTypes` | `→ as` | The available scheme types |
| `AccentColor`, `SchemeType`, `Seed` | properties | Read only. `Seed` is the seed color in use, also when following the system or flake-personalization-manager. They emit `PropertiesChanged` |
| `Changed` | signal | The colors were regenerated |

Invalid arguments get an `org.freedesktop.DBus.Error.InvalidArgs` reply, and change nothing.

## Following Flake Personalization Manager
The panel also follows the seed color and scheme variant of flake-personalization-manager (`org.flake.PersonalizationManager`, `/org/flake/PersonalizationManager`, interface `org.flake.PersonalizationManager`). On startup it reads `SeedColor` and `Variant` asynchronously and subscribes to `SeedChanged`, `VariantChanged`, and `PropertiesChanged`; every change regenerates the panel colors automatically.

All these D-Bus calls are asynchronous. If flake-personalization-manager is not installed, the requests fail in the background and the panel keeps reading the system highlight color and its local configuration.

Priority, per value:
- **Seed color**: `SetAccentColor` → `SeedColor` of flake-personalization-manager → system highlight color
- **Scheme type**: `SetSchemeType` → `Variant` of flake-personalization-manager → `tonal-spot`

When the wallpaper is set (for example through flake-desktop-panel), flake-personalization-manager recomputes the seed color and the panel updates itself through the signals above.

## Example
```sh
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetAccentColor s "#2196F3"
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetSchemeType s vibrant
```
