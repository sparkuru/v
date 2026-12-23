# hyw 2.1.0

[升级对照与参数说明](emotion.md) · [同条件实录](../../dist/hyw-2.1.0/review/comparison.mp4) · [14 种表情](../../dist/hyw-2.1.0/review/center-14.png)

hyw 2 最新版为 2.1.0。外观和动作微调沿用这两个模型目录。后髻和头部共用接缝处的变形，衣领和后颈位于发髻前方。
基于同级 hyw-2.5 的两个朝向。沿用原虹膜、眼睫和键鼠绑定，重建眉眼与口型联动。沿用原肖像的头部和下颌。使用 hyw-2.1/parts.png 的无发丝颈肩衬衫底图与两条透明鬓发，分开绘制，保留 2.5 的颈肩跟随幅度。后髻下半部取自原肖像，根部有重叠。刘海沿用原头部贴图，通过局部变形器分左右驱动。

| 参数 | 作用 |
| --- | --- |
| ParamLockNear / ParamLockFar | 两条独立长发网格，发根跟头部，末端滞后 |
| ParamBun | 低髻下部轻微回摆 |
| ParamFringeLeft / ParamFringeRight | 刘海左右两个局部区域 |
| ParamBreath | 躯干起伏，幅度在胸口最大 |

构建需将 FFmpeg 加入 PATH。使用 Cubism Core for Web 5.1.0 在本目录构建。校验依赖同级 hyw-2.5 的模型。打包依赖仓库的 bongocat/plugins/activity。

```sh
node build.cjs /absolute/path/to/live2dcubismcore.min.js
node verify.cjs /absolute/path/to/live2dcubismcore.min.js
python3 package.py
```

[模型包](../../dist/hyw-2.1.0/hyw-2.1.0.zip) · [dev 录屏](../../dist/hyw-2.1.0/desktop.mp4)

## 镜像和 Xbox 手柄版

先按上文完成键鼠打包，再执行以下命令。手柄图层复用同级 hyw-xbox 工程，构建需要 Pillow 和 DejaVu Sans Bold。

```sh
python3 -B gamepad.py
node verify-gamepad.cjs /absolute/path/to/live2dcubismcore.min.js
```

解压 hyw-all-2.1.0.zip，导入 hyw-2.1.0、hyw_mirror-2.1.0 以及 gamepad 下的两个目录。保留 gamepad 父目录，关闭宿主整体镜像。右摇杆直接驱动头部和眼球，松开回中，不走键鼠版的鼠标平滑及情绪视线权重。两个摇杆可按下，ABXY、十字、肩键、扳机和菜单按键共 14 张高亮图。扳机按开关显示。系统键未绑定。

[四款预览](../../dist/hyw-2.1.0/variants.png) · [全套模型](../../dist/hyw-2.1.0/hyw-all-2.1.0.zip)
