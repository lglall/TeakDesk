#pragma once

#include <QString>
#include <QStringList>

/**
 * @file TimeZoneCatalog.h
 * @brief 时钟时区目录：仅包含 `UTC` 与固定 `UTC±HH:MM` 偏移，共 105 项。
 *
 * 设计约束：
 * - 不枚举 `QTimeZone::availableTimeZoneIds()` 系统时区库，避免引入城市与 `Etc/*` 时区；
 * - 偏移覆盖 `-12:00` 到 `+14:00`，每 15 分钟一档；零偏移的唯一规范 ID 为 `UTC`；
 * - 固定偏移无夏令时，生命周期内偏移恒定；
 * - `AppSettings`（加载迁移、setter 校验）与 `DeskSdkSys`（SDK 目录与快照）共用本模块，规则集中维护。
 */
namespace TimeZoneCatalog {

/// 最小偏移秒数（UTC-12:00）
constexpr int kMinOffsetSeconds = -12 * 3600;
/// 最大偏移秒数（UTC+14:00）
constexpr int kMaxOffsetSeconds = 14 * 3600;
/// 偏移档位步长（15 分钟）
constexpr int kStepSeconds = 15 * 60;

/**
 * @brief 返回目录内全部规范时区 ID。
 * @return 共 105 项，按 UTC 偏移严格升序：`UTC-12:00` … `UTC-00:15`、`UTC`、`UTC+00:15` … `UTC+14:00`。
 */
QStringList allIds();

/**
 * @brief 严格判断 ID 是否为目录内规范 ID（不做城市/非规范写法迁移）。
 * @param id 待检查的时区 ID（调用方负责 trim 或按原样检查）。
 * @return `UTC` 或合法范围的 `UTC±HH:MM` 且分钟为 00/15/30/45，零偏移仅接受 `UTC` 时返回 true。
 */
bool contains(const QString &id);

/**
 * @brief 解析规范时区 ID 对应的固定偏移秒数。
 * @param id 待解析的时区 ID（必须为目录内规范 ID）。
 * @param offsetSeconds 输出参数，解析成功时写入偏移秒数（东区为正）。
 * @return 解析成功返回 true；非规范或超范围返回 false 且不修改输出参数。
 */
bool offsetSeconds(const QString &id, int *offsetSeconds);

/**
 * @brief 将固定偏移秒数格式化为规范时区 ID。
 * @param offsetSeconds 相对 UTC 的偏移秒数（东区为正）。
 * @return 偏移为 0 返回 `UTC`；15 分钟步长且在 `-12:00..+14:00` 内返回 `UTC±HH:MM`；否则返回空串。
 */
QString idForOffsetSeconds(int offsetSeconds);

/**
 * @brief 获取系统当前本地 UTC 偏移对应的规范时区 ID。
 * @return 本地偏移对应的目录内规范 ID；系统时区不可用、偏移非 15 分钟步长或超范围时回退 `UTC`。
 */
QString localOffsetId();

/**
 * @brief 将任意旧时区 ID 迁移为目录内规范 ID（仅用于加载旧配置）。
 * @param id 旧配置中的时区 ID（IANA 城市、`Etc/*`、非规范固定偏移或规范 ID）。
 * @return 规范 ID 原样返回；可解析的旧 ID 按当前时刻 UTC 偏移映射为规范 ID；无法解析返回空串。
 */
QString toCatalogId(const QString &id);

} // namespace TimeZoneCatalog
