# MyGitHub 开发约定

- 本地仓库用于源码开发、阅读和 Git 操作。构建、运行、测试和打包全部交给 GitHub Actions。通过 `$gitas` 推送到现有同名仓库，先查看工作区差异，保留未提交的无关修改。推送 main 后检查 Native CI，发布标签和已通过的主分支提交必须一致。
- C++20 业务逻辑放在 core。Win32 使用原生 C++，Android 使用系统 View 和 JNI，Linux 使用原生 CLI。macOS 暂留平台适配入口。新增开源依赖时核对源码、维护情况、许可证、版本和传递依赖，更新 docs/platforms.md 和 .github/check-dependencies.py。涉及当前协议、版本、兼容性或故障资料时先用 `$tavily`，以官方资料和 Actions 结果交叉核对。
- 版本同步更新 CMakeLists.txt、vcpkg.json 和 android/app/build.gradle。图形界面顶部显示版本，CLI 的 `--version`、`--verison` 和 `-V` 须输出当前版本。帮助 `-h` 须列全参数、默认值、默认与完整示例。普通日志和 `-d`、`-debug`、`--debug`、`-v` 的逐行诊断均以可读日期和时间开头。调试增加细节，颜色仅由 `-color` 开启，重定向、NO_COLOR 或终端不支持时使用纯文本。诊断不能输出凭据或解密数据。
- tests 中保留可运行用例，网络、文件、JNI 和平台窗口应包含真实连接或实际操作。新增功能同步维护 README、features.md、平台边界、用法与示例。检查三端依赖、版本、包内许可及 SHA-256。仅对超过 20 MiB 的独立可执行文件应用 UPX，校验后再发布。
