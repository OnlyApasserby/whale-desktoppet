#include "viewmodel/CompositeCompanionSource.h"

#include "core/MiniGameCompanion.h"

#include <utility>

namespace whalepet::viewmodel {

CompositeCompanionSource::CompositeCompanionSource(Sources sources)
    : m_sources(std::move(sources))
{
}

bool CompositeCompanionSource::attach(QString *error)
{
    Sources usable;
    usable.reserve(m_sources.size());
    QString lastError;
    for (std::unique_ptr<IGameCompanionSource> &source : m_sources) {
        if (source == nullptr) {
            continue;
        }
        QString sourceError;
        if (source->attach(&sourceError)) {
            usable.push_back(std::move(source));
        } else if (lastError.isEmpty()) {
            lastError = sourceError;
        }
    }
    m_sources = std::move(usable);
    if (m_sources.empty()) {
        if (error != nullptr) {
            *error = lastError.isEmpty() ? QStringLiteral("没有可用的陪玩数据源") : lastError;
        }
        return false;
    }
    m_attached = true;
    return true;
}

void CompositeCompanionSource::detach()
{
    for (std::unique_ptr<IGameCompanionSource> &source : m_sources) {
        if (source != nullptr) {
            source->detach();
        }
    }
    m_sources.clear();
    m_attached = false;
}

bool CompositeCompanionSource::readSnapshot(core::GameSnapshot *out, QString *error)
{
    if (!m_attached || out == nullptr) {
        return false;
    }
    // 优先返回「可用」的读数；若某来源提供了读数但不可用（如外部文件缺失），
    // 记住它作为兜底，继续询问后续来源——这样「小游戏不可用」不会挡住外部源。
    core::GameSnapshot fallback;
    bool haveFallback = false;
    for (std::unique_ptr<IGameCompanionSource> &source : m_sources) {
        if (source == nullptr) {
            continue;
        }
        core::GameSnapshot candidate;
        if (!source->readSnapshot(&candidate, error)) {
            continue;
        }
        if (candidate.available) {
            *out = candidate;
            return true;
        }
        if (!haveFallback) {
            fallback = candidate;
            haveFallback = true;
        }
    }
    if (haveFallback) {
        *out = fallback;
        return true;
    }
    return false;
}

bool CompositeCompanionSource::read(core::GameSample *out, QString *error)
{
    core::GameSnapshot snapshot;
    if (!readSnapshot(&snapshot, error)) {
        return false;
    }
    if (out != nullptr) {
        *out = core::gameSampleFromSnapshot(snapshot);
    }
    return true;
}

} // namespace whalepet::viewmodel
