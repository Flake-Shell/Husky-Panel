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
| `SetAccentColor` | `s` | `#rrggbb`或颜色名；空字符串`""`表示跟随flake-personalization-manager（不可用时跟随系统高亮色） |
| `SetSchemeType` | `s` | `ListSchemeTypes`之一：`tonal-spot`、`content`、`vibrant`、`expressive`、`fidelity`、`fruit-salad`、`monochrome`、`neutral`、`rainbow` |
| `Reset` | | 清除本地覆盖：可用时跟随flake-personalization-manager，否则恢复为系统高亮色和`tonal-spot` |
| `GetColors` | `→ a{ss}` | 当前全部颜色，如`primary` → `#rrggbb`（半透明颜色为`#aarrggbb`） |
| `ListSchemeTypes` | `→ as` | 可用的配色类型 |
| `AccentColor`、`SchemeType`、`Seed` | 属性 | 只读；`Seed`为实际使用的种子色，跟随系统或flake-personalization-manager时亦然。变化时发出`PropertiesChanged` |
| `Changed` | 信号 | 颜色已重新生成 |

无效参数会得到`org.freedesktop.DBus.Error.InvalidArgs`回应，且不会改变任何设置。

## 跟随Flake Personalization Manager
面板也会跟随flake-personalization-manager（`org.flake.PersonalizationManager`，对象路径`/org/flake/PersonalizationManager`，接口`org.flake.PersonalizationManager`）的种子色和配色类型。启动时异步读取`SeedColor`和`Variant`，并订阅`SeedChanged`、`VariantChanged`和`PropertiesChanged`；每次变化都会自动重新生成面板颜色。

以上所有D-Bus调用都是异步的。如果未安装flake-personalization-manager，请求会在后台失败，面板继续读取系统高亮色和本地配置。

优先级（按值分别判断）：
- **种子色**：`SetAccentColor` → flake-personalization-manager的`SeedColor` → 系统高亮色
- **配色类型**：`SetSchemeType` → flake-personalization-manager的`Variant` → `tonal-spot`

设置壁纸时（例如通过flake-desktop-panel），flake-personalization-manager会重新计算种子色，面板通过上述信号自动更新。

## 使用示例
```sh
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetAccentColor s "#2196F3"
$ busctl --user call cc.charofstring.HuskyPanel /cc/charofstring/HuskyPanel/Theme \
    cc.charofstring.HuskyPanel.Theme SetSchemeType s vibrant
```
