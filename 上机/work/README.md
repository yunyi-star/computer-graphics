# Backrooms Liminal — 第一视角低恐后室场景（OpenGL C++）

基于 **C++17 + OpenGL 3.3 Core + GLAD + GLFW 3.4 + GLM** 实现的第一视角低恐后室（The Backrooms）漫游程序。  
项目严格遵循全部课程硬性约束：**纯代码生成几何与程序化纹理、独立外部 `.vert`/`.frag` 着色器文件、零外部图片/模型/贴图/音频资产、每次启动随机生成连通多高程后室迷宫**。

---

## 快速构建与运行

### 方式一：MinGW-w64（推荐，Windows 已内置第三方源码，开箱即编译）

在 `work` 目录下执行：

```powershell
mingw32-make -j4
.\build\backrooms.exe
```

或直接双击运行 [`build.bat`](./build.bat)。

### 方式二：CMake + Visual Studio 2022 / MinGW

```powershell
cmake -B build-cmake
cmake --build build-cmake --config Release
.\build-cmake\Release\backrooms.exe
```

> 所有依赖源码（`glad`、`glfw-3.4`、`glm-0.9.8.5`）均已整理在 `third_party/` 目录下，无需额外手工配置全局系统库路径。

---

## 交互操作说明

| 按键 | 功能 |
| :--- | :--- |
| `W / A / S / D` | 第一人称平面移动（含平滑碰撞滑墙与连续坡道行走） |
| `鼠标移动` | 第一人称视角环顾（垂直俯仰角限制在 `±89°`） |
| `鼠标滚轮` | 微调相机视野 FOV（`35° ~ 75°`） |
| `Left Shift` | 略微加快行进步伐 |
| `F` | 开关手持应急手电筒（用于探索熄灭荧光灯暗区） |
| `V` | 开关复古 VHS / 伪纪录片摄像机后期滤镜 |
| `R` | 即时重新生成一套全新的随机后室布局 |
| `P` / `F12` | 截取当前画面为无损 `.bmp` 图片 |
| `Tab` | 切换鼠标指针锁定 / 释放 |
| `Esc` | 退出程序 |

### 命令行工具模式

```powershell
# 正常启动（每次启动自动使用真随机种子）
.\build\backrooms.exe

# 指定固定种子复现布局
.\build\backrooms.exe --seed 20261202

# 运行 30 组随机种子的拓扑连通性与碰撞物理自动化自检
.\build\backrooms.exe --verify 30

# 自动渲染并导出 8 个典型区域与光照视角的无损截图
.\build\backrooms.exe --capture build/raw_shots --seed 20261202
```

---

## 目录结构

```text
work/
├── CMakeLists.txt           # CMake 构建脚本（支持 VS2022 / 跨平台）
├── Makefile                 # MinGW-w64 快速构建脚本
├── build.bat                # Windows 一键编译脚本
├── README.md                # 本使用说明
├── PROJECT_DOC.md           # 完整项目说明文档（含场景架构、低恐设计意图与 8 张实景截图）
├── docs/screenshots/        # 文档配图（8 张实机渲染截图，程序运行时不加载任何图片）
├── include/                 # C++ 头文件（Camera.h, Shader.h, MazeGenerator.h 等）
├── src/                     # C++ 源文件（迷宫生成、几何构建、碰撞物理、程序化纹理、HUD、小地图）
├── shaders/                 # 独立 GLSL 着色器文件（8 个 .vert/.frag，运行时磁盘加载）
└── third_party/             # 课程环境包整理的 GLAD / GLFW 3.4 / GLM 0.9.8.5
```

详细设计说明、技术实现与 8 张不同区域及光照条件的运行截图请参阅 **[`PROJECT_DOC.md`](./PROJECT_DOC.md)**。
