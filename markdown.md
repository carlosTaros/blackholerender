\# 🌌 真实黑洞渲染器 (Black Hole Renderer) C++ 架构设计文档

\## 1. 项目概述

本项目旨在开发一个基于物理的真实黑洞渲染器。通过模拟光子在弯曲时空中的运动轨迹（测地线），结合吸积盘的体积渲染，实现具有极高视觉震撼力（酷炫）的黑洞图像。

\### 1.1 核心视觉特征（酷炫要素）

* \*\*引力透镜效应 (Gravitational Lensing)\*\*：背景星空的极度扭曲与多重成像。
* \*\*克尔度规 (Kerr Metric)\*\*：支持旋转黑洞，产生不对称的黑洞视界轮廓。
* \*\*多普勒集束效应 (Doppler Beaming)\*\*：吸积盘因高速旋转导致“一侧亮蓝，一侧暗红”的相对论性多普勒频移。
* \*\*体积光与自发光 (Volumetric Emission)\*\*：具有密度噪声的吸积盘，呈现流体和火焰般的质感。
* \*\*后期特效 (Post-Processing)\*\*：光晕 (Bloom)、色调映射 (ACES Tonemapping)、镜头光晕。

\---

\## 2. 核心技术栈建议

* \*\*核心语言\*\*: C++20
* \*\*数学库\*\*: GLM 或 Eigen (处理向量、矩阵与张量)
* \*\*图形 API\*\*: Vulkan 或 OpenGL 4.5+ (强依赖 Compute Shader 进行光线步进) / 或选用 CUDA 进行纯计算渲染。
* \*\*UI 与 交互\*\*: GLFW + Dear ImGui (实时调节黑洞质量、自旋、吸积盘密度等参数)
* \*\*并行加速\*\*: C++ `std::thread` 线程池 (如果做纯 CPU 离线渲染)

\---

\## 3. 架构分层设计

整个系统分为五大核心层：\*\*应用层\*\*、\*\*核心组件层\*\*、\*\*物理引擎层\*\*、\*\*场景层\*\*、\*\*渲染管线层\*\*。

\### 3.1 架构图 (Mermaid)

\```mermaid

graph TD

subgraph App Layer

A[Application] --> B[Window Manager / GLFW]

A --> C[UI Manager / ImGui]

end

subgraph Scene Layer

D[Scene] --> E[Relativistic Camera]

D --> F[BlackHole Entity]

D --> G[Accretion Disk Data]

D --> H[Environment Map / Skybox]

end

subgraph Physics & Math Layer

I[Metric Solver] --> J[Schwarzschild Metric]

I --> K[Kerr Metric]

I --> L[RK4 Integrator]

end

subgraph Render Layer

M[Render Engine] --> N[Compute Shader Ray Marcher]

M --> O[Volumetric Integrator]

M --> P[Post-Processor Bloom/ToneMap]

end

A --> D

D --> M

F --> I

M --> B
