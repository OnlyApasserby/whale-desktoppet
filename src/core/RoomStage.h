#pragma once

// 房间舞台的纯几何规则（零 Qt，可脱界面单测）—— docs/ROOM.md §3。
//
// 职责（只有几何，不含任何界面与业务）：
//   * 把「角色脚底坐标」夹取到房间地板的**可行走梯形**内（远端窄、近端宽，模拟透视）；
//   * 按纵深给出角色绘制高度（远端小、近端大）；
//   * 由脚底点推导角色绘制矩形（归一化坐标，界面层乘以窗口尺寸即可）。
//
// 为什么用归一化坐标：房间背景是 2848×1490 的大图，界面窗口是 960×502；
// 归一化后几何常量与分辨率解耦，换图/换窗口尺寸都不用重算常量。
//
// 常量取值来自实测的房间图（见 docs/ROOM.md§2 的网格标定）：
//   地板远端（踢脚线下沿）≈ y 0.885，近端 = 图底 0.985；
//   远端可行走区在床与门之间（x 0.63~0.975），近端几乎整幅地板（x 0.02~0.975）。

namespace whalepet::core {

// 归一化点 / 矩形（矩形 y 为**顶边**；脚底点 y 为角色站立基线）
struct RoomPoint {
    double x = 0.5;
    double y = 0.95;
};

struct RoomRect {
    double x = 0.0;
    double y = 0.0;
    double w = 0.0;
    double h = 0.0;
};

// 舞台配置：全部为相对房间图的比例，取值范围 [0, 1]
struct RoomStageConfig {
    // 地板可行走带的纵深范围（脚底 y）
    double floorFarY = 0.885;
    double floorNearY = 0.985;

    // 可行走梯形：远端 / 近端的左右界
    double xLeftFar = 0.63;
    double xRightFar = 0.975;
    double xLeftNear = 0.02;
    double xRightNear = 0.975;

    // 角色绘制高度（占房间图高的比例）：远端 / 近端
    double heightFar = 0.40;
    double heightNear = 0.46;

    // 角色雪碧图单格的宽高比（宽 / 高）
    double characterAspect = 192.0 / 208.0;
};

inline double roomStageClampValue(double v, double lo, double hi)
{
    if (hi < lo) {
        return lo;
    }
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

// 纵深插值系数：floorFarY → 0，floorNearY → 1（超出范围时夹取）
inline double roomStageDepthT(const RoomStageConfig &cfg, double y)
{
    const double span = cfg.floorNearY - cfg.floorFarY;
    if (span <= 0.0) {
        return 0.0;
    }
    return roomStageClampValue((y - cfg.floorFarY) / span, 0.0, 1.0);
}

// 该纵深处可行走区的左界 / 右界 / 角色高度
inline double roomStageLeftAt(const RoomStageConfig &cfg, double y)
{
    const double t = roomStageDepthT(cfg, y);
    return cfg.xLeftFar + (cfg.xLeftNear - cfg.xLeftFar) * t;
}

inline double roomStageRightAt(const RoomStageConfig &cfg, double y)
{
    const double t = roomStageDepthT(cfg, y);
    return cfg.xRightFar + (cfg.xRightNear - cfg.xRightFar) * t;
}

inline double roomStageHeightAt(const RoomStageConfig &cfg, double y)
{
    const double t = roomStageDepthT(cfg, y);
    return cfg.heightFar + (cfg.heightNear - cfg.heightFar) * t;
}

// 是否落在可行走区内（含 tolerance 容差，默认 1e-9）
inline bool roomStageContains(const RoomStageConfig &cfg, RoomPoint feet, double tolerance = 1e-9)
{
    if (feet.y < cfg.floorFarY - tolerance || feet.y > cfg.floorNearY + tolerance) {
        return false;
    }
    const double left = roomStageLeftAt(cfg, feet.y);
    const double right = roomStageRightAt(cfg, feet.y);
    return feet.x >= left - tolerance && feet.x <= right + tolerance;
}

// 把期望脚底点夹到可行走区内：先夹纵深，再按该深度的左右界夹横向
inline RoomPoint roomStageClampFeet(const RoomStageConfig &cfg, RoomPoint feet)
{
    RoomPoint out;
    out.y = roomStageClampValue(feet.y, cfg.floorFarY, cfg.floorNearY);
    const double left = roomStageLeftAt(cfg, out.y);
    const double right = roomStageRightAt(cfg, out.y);
    out.x = roomStageClampValue(feet.x, left, right);
    return out;
}

// 脚底点 → 角色绘制矩形（归一化；水平居中于脚底点，底边贴脚底）
inline RoomRect roomStageCharacterRect(const RoomStageConfig &cfg, RoomPoint feet)
{
    const double h = roomStageHeightAt(cfg, feet.y);
    const double w = h * cfg.characterAspect;
    RoomRect rect;
    rect.w = w;
    rect.h = h;
    rect.x = feet.x - w * 0.5;
    rect.y = feet.y - h;
    return rect;
}

} // namespace whalepet::core
