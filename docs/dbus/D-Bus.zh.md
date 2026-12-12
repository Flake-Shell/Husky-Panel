# D-Bus控制
面板的颜色可以通过D-Bus修改。修改会立即生效，并保存至`~/.config/marcus.husky.panel/theme.conf`，重启后依然有效。

所有颜色都由一个强调色通过[Material Color Utilities](https://github.com/material-foundation/material-color-utilities)生成。生成时会为保证对比度而调整深浅，因此最终的主色通常与强调色相近，但不完全相同。

## D-Bus地址
- **会话总线服务**：`cc.charofstring.HuskyPanel`
- **对象**：`/cc/charofstring/HuskyPanel/Theme`
- **接口**：`cc.charofstring.HuskyPanel.Theme`

## 成员与签名
| 成员 | 签名 | 说明 |
| --- | --- | --- |
| `SetAccentColor` | `s` | `#rrggbb`或颜色名；空字符串`""`表示跟随系统高亮色 |
| `SetSchemeType` | `s` | `ListSchemeTypes`之一：`tonal-spot`、`content`、`vibrant`、`expressive`、`fidelity`、`fruit-salad`、`monochrome`、`neutral`、`rainbow` |
| `Reset` | | 恢复为系统高亮色和`tonal-spot` |
| `GetColors` | `→ a{ss}` | 当前全部颜色，如`primary` → `#rrggbb`（半透明颜色为`#aarrggbb`） |
| `ListSchemeTypes` | `→ as` | 可用的配色类型 |
| `AccentColor`、`SchemeType`、`Seed` | 属性 | 只读；`Seed`为实际使用的强调色，跟随系统时亦然。变化时发出`PropertiesChanged` |
| `Changed` | 信号 | 颜色已重新生成 |

无效参数会得到`org.freedesktop.DBus.Error.InvalidArgs`回应，且不会改变任何设置。

## 使用示例
```sh
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetAccentColor s "#2196F3"
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetSchemeType s vibrant
```
