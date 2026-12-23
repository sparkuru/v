# hyw 1 肩前键鼠版

导入 `hyw` 或 `hyw_mirror` 文件夹。镜像版只翻转人物，请关闭宿主自带的镜像开关。两版都需要各自的两张纹理。原版仍在 `../hyw`。公开发行包只包含运行模型，不包含制作工程。

```text
Tab    Q    W    E    R
Shift  A    S    D    F
Ctrl   Alt  Space
```

粉色表示按下。键盘 R 和鼠标右键分别由 ParamKeyR 和 ParamKeyMouseRight 控制。Vlaina 绑定见各自的 vlaina.json。BongoCat 需要带新增映射的构建才能响应 Tab、R、F，旧程序里的内置模型不会自动更新。

## 重建

保留同级原版目录及本目录的 JSON 文件。在本目录依次运行以下命令。绘图使用 Pillow 和 DejaVu Sans Bold。验证脚本需要自备 Cubism Core for Web。

```sh
python3 draw.py
python3 build.py
python3 project/build_project.py
node verify.cjs /path/to/live2dcubismcore.min.js
```

运行版基于原版两份 MOC3 的固定布局生成，沿用原人物网格、物理、动作和镜像校正。第二张纹理包含键鼠底图和独立的高亮图层。可编辑工程从原版 PSD2Live 历史追加新版本，和运行版共用 art/layers.json 及图层素材。两者独立生成，重新编辑工程后需要单独导出和处理镜像。

preview 为 Cubism Core 输出网格的软件渲染预览。尚未在 Windows 宿主或 PSD2Live 编辑器内实测。
