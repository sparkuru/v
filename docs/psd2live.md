# PSD2Live 3.8.4 本地修正版

上游 [PSD2Live](https://github.com/tsunehimatoi/psd2live) v3.8.4 的源码加上 `live2d-cubism/` 中的补丁：修正导出的 Cubism `physics3.json` 里物理参数 id，并让科学计数法数字在写出前展开。补丁针对 3.8.4；安装包和构建产物不包含在仓库中，按下面的链接自行下载、校验、打补丁。

## 补丁内容

补丁来源是本地对 3.8.4 工作树的改动，导出为 [`psd2live-3.8.4-local.patch`](../live2d-cubism/patches/psd2live-3.8.4-local.patch)，共 4 个文件、+78/−11。

| 文件 | 改动 |
| --- | --- |
| `targets/cubism/.../Cubism3Json.kt` | `normalize` 改为遍历 JSON 树，只对非字符串且整段匹配的数字做 `BigDecimal.toPlainString()`；旧实现在序列化后的整段文本上做正则替换，字符串里的指数写法也会被改写，命中位置还可能只是数字的一部分 |
| `umamo/.../moc3/Moc3Sidecars.kt` | 物理 sidecar 也进入 id 重写流程：`PhysicsSettings[].Input[].Source`、`Output[].Destination` 中 `Target = Parameter` 的 id 换成 moc 实际写入的 id；`Target` 不是 `Parameter` 的条目、以及不需要改写的 id 保持原样 |
| `umamo/.../moc3/Moc3SidecarIdsTest.kt` | 覆盖物理 sidecar 的 id 改写，校验未映射 id 原样保留 |
| `targets/cubism/.../Cubism3JsonNormalizeTest.kt`（新增） | 覆盖指数数字展开，并确认字符串里的 `1e3`、`2.5e-2` 不被改写 |

改动的直接效果：Cubism Framework 读取 `physics3.json` 时不再因为参数 id 与 moc 不一致而找不到输入/输出参数，也不会因为 `1e-7` 这类写法被判为语法错误。补丁不改变 `.psd2live` 工程格式，不涉及渲染。

## 下载原版

| 内容 | 链接 | 校验值 |
| --- | --- | --- |
| 源码 tarball（v3.8.4） | [github.com/tsunehimatoi/psd2live/archive/refs/tags/v3.8.4.tar.gz](https://github.com/tsunehimatoi/psd2live/archive/refs/tags/v3.8.4.tar.gz) | SHA-256 `3427eb7ea7f0b93ba6388f9cb2d6cfb20c48b6b34355a6a0a5e7b02a07578b9b`，17,796,968 字节 |
| 版本页与发布说明 | [v3.8.4 release](https://github.com/tsunehimatoi/psd2live/releases/tag/v3.8.4) | tag 指向提交 `825fc0630f32b1b8613ef4eb936f361edb1cb91c` |
| 上游许可 | [LICENSE](https://github.com/tsunehimatoi/psd2live/blob/v3.8.4/LICENSE) | 本仓库副本：[`PSD2Live-LICENSE.txt`](../live2d-cubism/patches/PSD2Live-LICENSE.txt)（GPL-3.0） |

上表哈希于 2026-11-22 下载时校验，脚本每次执行都会重新检查。补丁与 tag `v3.8.4` 精确对应；对 `master` 后续提交或其他版本不做保证。也可以改用 `git clone --branch v3.8.4 --depth 1 https://github.com/tsunehimatoi/psd2live.git`，打补丁前工作树必须是干净的。

Cubism 相关的其余工具不在本仓库，按需从官方取得：

- Live2D Cubism Editor：<https://www.live2d.com/en/download/cubism/>
- Cubism SDK for Web：<https://www.live2d.com/en/sdk/download/web/>（源码构建用内置渲染，不装 SDK 也能生成运行文件）

## 使用脚本

[`install-psd2live.sh`](../live2d-cubism/install-psd2live.sh) 负责下载、校验、解压、打补丁，可选构建。默认写入 `live2d-cubism/` 下的 `sources/`、`cache/`、`runtime-patched/`。以下从本仓库根目录进入 `live2d-cubism/`，再选择一条用法；也可按[新设备工作流程](new-device.md)使用容器。

```bash
cd live2d-cubism
# 以下命令任选一条
./install-psd2live.sh --check-only          # 只校验：下载到缓存，在临时目录试打补丁，不留源码树
./install-psd2live.sh                        # 下载并解压到 sources/psd2live-3.8.4，打补丁
./install-psd2live.sh --archive ~/download/psd2live-v3.8.4.tar.gz
./install-psd2live.sh --test --build         # 跑两个模块的测试，再构建 app image
```

| 选项 | 作用 |
| --- | --- |
| `--archive PATH` | 用本地 tarball，不联网下载；仍校验 SHA-256 |
| `--dest DIR` | 源码树上级目录，默认 `./sources` |
| `--cache DIR` | 下载缓存，默认 `./cache`；已有且哈希正确的包会复用 |
| `--runtime-out DIR` | 构建产物输出目录，默认 `./runtime-patched` |
| `--check-only` | 只验证压缩包和补丁，不写 `--dest` |
| `--build` | `./gradlew createDistributable` 构建 app image 并复制到输出目录 |
| `--allow-non-jbr` | 构建时加 `-Ppsd2live.allowNonJbr=true`，允许用非 JBR 的 JDK 打包 |
| `--test` | 先跑 `:umamo:test :targets:cubism:test` |
| `--reuse-existing` | 已有源码时先检查补丁处于应用状态，然后复用；不检查其他本地修改 |
| `--force` | 覆盖已存在的源码树或产物目录 |

重复执行时默认不会覆盖已有源码树。中断后可用 `--reuse-existing` 继续，但它不会验证补丁以外的本地修改；如输出目录已有运行时，仍需选择其他输出目录或明确处理现有内容。`--force` 会删除并替换已有目标，应先确认内容可以丢弃。

脚本检查 `git`、`tar`、`sha256sum` 或 `shasum`。在宿主机构建和测试需要完整的 JDK 21：`java -version` 与 `javac -version` 都应可用；只有 Java 运行时不足以编译。如果 JDK 不在默认路径，按安装位置设置 `JAVA_HOME`。Docker 路线将 JDK 放在镜像内。

## Windows 手动步骤

脚本是 Bash。Windows 上可按同样顺序手工执行；先将三个路径替换成自己的文件及已存在的工作目录：

```powershell
$archive = 'C:\path\to\psd2live-v3.8.4.tar.gz'
$patch = 'C:\path\to\repository\live2d-cubism\patches\psd2live-3.8.4-local.patch'
$destination = 'C:\path\to\work-directory'
(Get-FileHash $archive -Algorithm SHA256).Hash.ToLower()
# 应为 3427eb7ea7f0b93ba6388f9cb2d6cfb20c48b6b34355a6a0a5e7b02a07578b9b
tar -xzf $archive -C $destination
$source = Join-Path $destination 'psd2live-3.8.4'
$previousCeiling = $env:GIT_CEILING_DIRECTORIES
try {
  $env:GIT_CEILING_DIRECTORIES = (Resolve-Path $destination).Path
  git -C $source apply --check -p1 $patch
  if ($LASTEXITCODE -ne 0) { throw 'Patch check failed' }
  git -C $source apply -p1 $patch
  if ($LASTEXITCODE -ne 0) { throw 'Patch application failed' }
} finally {
  if ($null -eq $previousCeiling) {
    Remove-Item Env:GIT_CEILING_DIRECTORIES -ErrorAction SilentlyContinue
  } else {
    $env:GIT_CEILING_DIRECTORIES = $previousCeiling
  }
}
```

Windows 10 1803 以后自带 `tar.exe`。这里限制 Git 的仓库发现范围，防止源码位于另一个 Git 仓库下时补丁被静默跳过；本次验证使用 Linux 容器，Windows 手工步骤尚未实测。

## 构建

需要在下载并打补丁后的 **PSD2Live 源码根目录**执行，Gradle 用自带的 Wrapper（9.6.1），需 JDK 21：

```bash
./gradlew :umamo:test :targets:cubism:test
./gradlew createDistributable
```

- 产物在 `build/compose/binaries/main/app/PSD2Live/`，入口 `bin/PSD2Live`（Windows 为 `PSD2Live.exe`）。
- 打包（`createDistributable`、`packageExe`、Deb）要求 JetBrains Runtime 21 SDK；其他 JDK 需要加 `-Ppsd2live.allowNonJbr=true`。只跑测试和 `run` 不要求 JBR。
- Windows 的 `packageExe` 还需要 Inno Setup 6 和 Windows SDK 的 `mt.exe`，路径由上游构建脚本自行探测。
- Linux 上的 `createDistributable` 生成的是 Linux 镜像；要给 Windows 用，需在 Windows 上构建。

本补丁针对 3.8.4 源码，曾在干净源码上检查并应用；此前本地构建出的 `runtime-patched` 来自同一份补丁，未因此次整理重新构建 Windows 安装包。

## 校验与回滚

```bash
source_dir=/absolute/path/to/psd2live-3.8.4
patch_file=/absolute/path/to/repository/live2d-cubism/patches/psd2live-3.8.4-local.patch
GIT_CEILING_DIRECTORIES="$(dirname "$source_dir")" git -C "$source_dir" apply --check -p1 "$patch_file"
GIT_CEILING_DIRECTORIES="$(dirname "$source_dir")" git -C "$source_dir" apply --stat -p1 "$patch_file"
```

上面的 `--check` 用于未打补丁的源码；已打补丁的源码可加 `--reverse --check`。确认要回滚时，也须设置同一 `GIT_CEILING_DIRECTORIES`，再将检查选项改成 `--reverse`。源码树不放进版本库，`.gitignore` 已排除 `sources/`、`cache/`、`runtime-patched/`。

## 重新生成补丁

补丁是在 3.8.4 工作树上改动后导出的。新增文件需要先 `git add -N`，否则不会出现在 `git diff` 里：

```bash
git -C <clean-3.8.4-tree> status --short      # 确认基线干净，tag 为 v3.8.4
# 应用改动后
git -C <work-tree> add -N targets/cubism/src/test/kotlin/io/github/psd2live/targets/cubism/Cubism3JsonNormalizeTest.kt
git -C <work-tree> diff --no-color > live2d-cubism/patches/psd2live-3.8.4-local.patch
```

生成后按上一节在干净树上跑一次 `git apply --check`，再更新本文件和脚本里的 SHA-256 / 版本号。

## 许可

上游 PSD2Live 为 GPL-3.0，副本见 [`PSD2Live-LICENSE.txt`](../live2d-cubism/patches/PSD2Live-LICENSE.txt)。分发打过补丁的构建产物时，需要同时提供对应源码（含本补丁）和许可文本。补丁本身不额外声明许可，随上游代码一起按 GPL-3.0 处理。
