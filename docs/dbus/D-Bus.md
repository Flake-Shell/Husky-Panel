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
| `SetAccentColor` | `s` | `#rrggbb`, a color name, or empty `""` to follow the system highlight color |
| `SetSchemeType` | `s` | One of `ListSchemeTypes`: `tonal-spot`, `content`, `vibrant`, `expressive`, `fidelity`, `fruit-salad`, `monochrome`, `neutral`, `rainbow` |
| `Reset` | | Back to the system highlight color and `tonal-spot` |
| `GetColors` | `→ a{ss}` | Every color in use, e.g. `primary` → `#rrggbb` (`#aarrggbb` for translucent ones) |
| `ListSchemeTypes` | `→ as` | The available scheme types |
| `AccentColor`, `SchemeType`, `Seed` | properties | Read only. `Seed` is the accent color in use, also when following the system. They emit `PropertiesChanged` |
| `Changed` | signal | The colors were regenerated |

Invalid arguments get an `org.freedesktop.DBus.Error.InvalidArgs` reply, and change nothing.

## Example
```sh
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetAccentColor s "#2196F3"
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetSchemeType s vibrant
```
