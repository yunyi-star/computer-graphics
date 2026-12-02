# 计算机图形图像处理 — 第一视角低恐后室场景（OpenGL C++）

基于 **C++17 + OpenGL 3.3 Core + GLAD + GLFW 3.4 + GLM** 纯代码构建的第一视角低恐后室（*Backrooms Liminal*）漫游项目。  
完整项目源码、独立 GLSL 着色器、说明文档与实机渲染截图均位于 **[`上机/work/`](./上机/work/)** 目录。

> **完整项目说明文档（含设计意图与 8 张实景截图）**：👉 **[`上机/work/PROJECT_DOC.md`](./上机/work/PROJECT_DOC.md)**

---

## 实景效果预览

| 主大厅与立柱（Level 0 明亮荧光灯） | 低层潮湿区与远端冷绿信标（Level -1） |
| :---: | :---: |
| ![主大厅](./上机/work/docs/screenshots/01_main_lobby.png) | ![低层潮湿区](./上机/work/docs/screenshots/04_lower_damp_sector.png) |

| 下坡通道（0 → -1 层） | 上坡通道与指示灯箱（0 → +1 层） |
| :---: | :---: |
| ![下坡通道](./上机/work/docs/screenshots/03_downward_ramp.png) | ![上坡通道](./上机/work/docs/screenshots/05_upward_ramp.png) |

| 异常死胡同：无把手封死暗门与冷绿光源 | 故障暗区与手持应急手电筒对比 |
| :---: | :---: |
| ![异常死胡同](./上机/work/docs/screenshots/07_anomalous_alcove.png) | ![故障暗区手电](./上机/work/docs/screenshots/08_dim_pocket_flashlight.png) |

---

## 核心特性一览

- **纯程序化生成**：100% C++ 代码生成三维建筑几何（墙体、踢脚线、吊顶、立柱、嵌入式灯箱、封死暗门、配电箱线管、百叶观察窗、指示灯箱）与运行时算法纹理（周期函数壁纸、编织地毯、吸音吊顶网格、多尺度 fBM 水渍噪声），**零外部图片/模型/贴图/音频资产**。
- **独立外部着色器**：4 组 8 个 `.vert`/`.frag` 文件位于 `上机/work/shaders/`，运行时从磁盘读取编译，零内联 GLSL。
- **随机多高程连通迷宫**：每次启动随机生成，必含 3×3 主大厅、25~28 条走廊、多转角、多分支与环路、平滑上坡（0→+1 层）与下坡（0→-1 层），经 30 组随机种子 BFS 全连通与防穿墙碰撞自动化验证通过。
- **动态光照与氛围**：每帧动态上传最近 16 盏天花板荧光灯（平方反比距离衰减 + 局部平缓老化频闪，无强闪）、分区指数平方雾、手持应急手电筒（`F`）、复古 VHS 摄像机滤镜（`V`）、右上角三层高程俯视小地图、窗口标题栏与左上角 HUD 双重实时显示 FPS 与相机 `(x, y, z)` 坐标。

---

## 快速构建与运行

```powershell
cd 上机/work
mingw32-make -j4
.\build\backrooms.exe
```

也支持通过 `上机/work/CMakeLists.txt` 使用 CMake / Visual Studio 2022 构建，详细操作说明请查看 [`上机/work/README.md`](./上机/work/README.md) 与 [`上机/work/PROJECT_DOC.md`](./上机/work/PROJECT_DOC.md)。
