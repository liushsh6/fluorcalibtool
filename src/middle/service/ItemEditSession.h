#pragma once
#include "database/po/ItemPo.h"
#include <QHash>
#include <QObject>
#include <optional>
class ItemRepository;
using IdMap = QHash<EntityId, EntityId>;
class ItemEditSession : public QObject {
  Q_OBJECT
public:
  static ItemEditSession &instance();
  explicit ItemEditSession(QObject *parent = nullptr);
  explicit ItemEditSession(ItemRepository &repository,
                           QObject *parent = nullptr);
  bool hasItem() const { return working.has_value(); }
  const ItemPo &current() const;
  bool replaceWorking(ItemPo next, QString *error = nullptr);
  bool isDirty() const;
  bool open(EntityId itemId, QString *error = nullptr);
  bool create(ItemPo document, QString *error = nullptr);
  bool commit(QString *error = nullptr);
  void discard();
  void clear();
signals:
  void itemChanged();
  void signalDefinitionChanged();
  void dirtyChanged(bool dirty);
  void committed(IdMap assignedIds);

private:
  ItemRepository *
      repository; // 借用的试剂仓储，负责加载与事务提交，生命周期须覆盖编辑会话。
  std::optional<ItemPo>
      base; // 最近加载或提交成功的快照；新建且未保存的试剂没有此快照。
  std::optional<ItemPo>
      working; // 当前完整编辑值；无值表示尚未打开试剂，与 base 比较判断是否修改。
};
