# hyw 1 Xbox 手柄版

Vlaina 使用 hyw-xbox-vlaina.zip 中 vlaina 目录下的模型，按正方形模型画布定位按键。BongoCat 使用 hyw-xbox.zip，按宽屏窗口定位。请勿混用两个版本的 resources。

手柄版与原有的 hyw 键鼠版可并存。正式发行包按宿主分别提供，以下文件名用于本地重建。

1. 解压 `hyw-xbox.zip`，保留名为 `gamepad` 的父目录。BongoCat 导入时根据路径中的这个目录名识别手柄模式。
2. 在 BongoCat 的模型导入界面选择 `gamepad/hyw_mirror_xbox`（人物镜像）或 `gamepad/hyw_xbox`（正向）。也可以选择整个 `gamepad` 目录导入两版。关闭宿主整体镜像以便阅读按键。
3. 从模型菜单选择手柄版。要切回键鼠，重新选择原有的 `hyw_mirror` 或 `hyw`。本包不会修改原模型。

手柄版只用右摇杆控制角色朝向和视线，松开回中，鼠标不参与跟随。左右摇杆按实际方向偏移，按下摇杆时外圈变粉。ABXY、十字键、LB/RB、LT/RT、View/Menu 按下时高亮。扳机按开关显示。BongoCat 的左右按键图片每侧同时显示一个，摇杆另行驱动。未绑定 Xbox 系统键。

采用 [BongoCat 官方手柄示例](https://github.com/vladelaina/BongoCat/tree/v1.15.0/resources/assets/models/gamepad) 的 CatParamStick 参数及 resources/left-keys、resources/right-keys 结构。画面按 612∶354 设计。Vlaina 兼容性和 Xbox 实机响应尚未验证。

## 从仓库重建

在 public/hyw-xbox 下运行 `python3 -B package.py /path/to/live2dcubismcore.min.js`。需要同级 hyw 和 hyw-v4 原始素材、Python 3.10+、Pillow、DejaVu Sans Bold、Node.js 和自行取得的 Cubism Core for Web。脚本生成模型、封面、静态预览和 ZIP，检查双摇杆、复位、按下、角色网格与按键图位置。预览来自离线渲染。
