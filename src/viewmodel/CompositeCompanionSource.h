#pragma once

// EX15：陪玩数据源的**有序复合**。
//
// 用途：宿主按「可见小游戏（EX4）→ 外部游戏（EX15）」的顺序组装候选，
// 逐个询问中立快照，取**首个成功返回**者；全部不提供时返回 false（不伪造）。
//
// 与具体来源无关：新增来源只需实现 IGameCompanionSource 并加入列表。

#include "viewmodel/IGameCompanionSource.h"

#include <memory>
#include <vector>

namespace whalepet::viewmodel {

class CompositeCompanionSource : public IGameCompanionSource {
public:
    using Sources = std::vector<std::unique_ptr<IGameCompanionSource>>;

    explicit CompositeCompanionSource(Sources sources);

    bool attach(QString *error) override;
    void detach() override;
    bool attached() const override { return m_attached; }
    bool read(core::GameSample *out, QString *error) override;
    bool readSnapshot(core::GameSnapshot *out, QString *error) override;
    bool invalidated() const override { return false; }

    std::size_t attachedCount() const { return m_sources.size(); }

private:
    Sources m_sources; // attach() 成功后只保留可用来源
    bool m_attached = false;
};

} // namespace whalepet::viewmodel
