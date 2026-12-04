# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

Xmake 项目（C++17，桌面客户端 + CLI + MCP + 移动端），不是 npm/cargo 单包工程。根目录 `README.md` 是英文项目主页，中文版在 `README_ZH.md`。

构建与测试（命令易猜错，以源码为准）：

- 默认配置构建桌面端：`xmake f -c -m release -y && xmake b -vy crossdesk && xmake r crossdesk`。单独构建 CLI 需 `sh apps/cli/scripts/prepare-deps.sh` 后 `xmake f -y --CROSSDESK_BUILD_DESKTOP=n --CROSSDESK_BUILD_CLI=y --USE_CUDA=n -m release` 再 `xmake build crossdesk-cli`。参数与打包细节见 `@docs/BUILD_EN.md`。
- 测试目标默认不编译；按需显式构建：`xmake f -m debug && xmake b crossdesk_wire_test keyboard_state_wire_test`。桌面测试在 `apps/desktop/tests/`，wire 测试在 `libs/wire/tests/`。
- MCP 源码构建：`cd apps/mcp && npm ci && npm run build`；仅类型检查 `npm run check`。
- 依赖包含 git 子模块 `deps/submodules/minirtc`；新克隆须 `--recurse-submodules` 或 `git submodule update --init --recursive`。

各子系统的详细说明按需查阅，不必塞进本文件：CLI 见 `apps/cli/README.md`，MCP 见 `apps/mcp/DEVELOPMENT.md`，iOS 见 `apps/ios/README.md`，本地化见 `localization/README.md`。

本仓库是多平台工程，子目录（如 `apps/mcp/`、`apps/desktop/`）若存在自己的 CLAUDE.md 会在进入该目录时自动加载。
