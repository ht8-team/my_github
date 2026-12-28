# macOS 接入预留

本版本不编译、不签名、不发布 macOS 应用。后续原生界面可在本目录添加平台目标，使用 CMake 已有的 `mygh` 静态库。

- 通过 `core/github.hpp` 的 `execute` 按请求传入当前账号副本。切换账号后丢弃先前界面上尚未返回的结果。平台负责浏览器、授权提示和 Keychain 存取。
- `core/backup.hpp` 处理兼容的 AES ZIP。使用 `core/webdav.hpp` 的 `syncProfiles` 时，空值表示下载预览，非空账号数组表示上传合并。下载后先确认目标身份和代理再写入 Keychain。
- `core/local.hpp` 暴露本地仓库操作。文件选择、目录权限与沙盒书签留在平台层。接入时先在 Actions 验证路径编码、证书信任和安全存储。
