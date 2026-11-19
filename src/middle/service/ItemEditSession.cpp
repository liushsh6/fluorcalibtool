#include "ItemEditSession.h"
#include "database/item/ItemValidation.h"
#include "database/store/ItemRepository.h"
#include <stdexcept>

ItemEditSession &ItemEditSession::instance() {
  static ItemEditSession session;
  return session;
}
ItemEditSession::ItemEditSession(QObject *parent)
    : ItemEditSession(ItemRepository::instance(), parent) {}
ItemEditSession::ItemEditSession(ItemRepository &store, QObject *parent)
    : QObject(parent), repository(&store) {}
const ItemPo &ItemEditSession::current() const {
  Q_ASSERT(working.has_value());
  return *working;
}
bool ItemEditSession::isDirty() const {
  return working && (!base || *working != *base);
}
bool ItemEditSession::replaceWorking(ItemPo next, QString *error) {
  if (error)
    error->clear();
  if (!working || next.id != working->id) {
    if (error)
      *error = tr("修改不属于当前试剂。");
    return false;
  }
  normalizeEmptyBindings(next);
  bool signalChanged = next.peakAlgor != working->peakAlgor ||
                       next.collectingPoints != working->collectingPoints ||
                       next.peaks != working->peaks;
  for (const auto &sub : next.subItems) {
    const auto *previous = findEntityById(working->subItems, sub.id);
    if (previous && (sub.p1 != previous->p1 || sub.p2 != previous->p2 ||
                     sub.p3 != previous->p3 || sub.formulaType != previous->formulaType))
      signalChanged = true;
  }
  if (signalChanged) {
    for (auto &curve : next.curves) {
      curve.coefficients.reset();
      curve.coefficientBlob.clear();
    }
  }
  const auto validation = validateItem(next, ValidationMode::Draft);
  if (!validation) {
    if (error)
      *error = validation.message();
    return false;
  }
  if (*working == next)
    return true;
  const bool dirty = isDirty();
  working = std::move(next);
  if (signalChanged)
    emit signalDefinitionChanged();
  emit itemChanged();
  if (dirty != isDirty())
    emit dirtyChanged(isDirty());
  return true;
}
bool ItemEditSession::open(EntityId id, QString *error) {
  if (isDirty()) {
    if (error)
      *error = tr("请先保存或放弃当前修改。");
    return false;
  }
  ItemPo loaded;
  if (!repository->load(id, loaded, error))
    return false;
  base = loaded;
  working = std::move(loaded);
  emit itemChanged();
  emit dirtyChanged(false);
  return true;
}
bool ItemEditSession::create(ItemPo document, QString *error) {
  if (error)
    error->clear();
  if (isDirty()) {
    if (error)
      *error = tr("请先保存或放弃当前修改。");
    return false;
  }
  normalizeEmptyBindings(document);
  const auto validation = validateItem(document, ValidationMode::Draft);
  if (!validation) {
    if (error)
      *error = validation.message();
    return false;
  }
  base.reset();
  working = std::move(document);
  emit itemChanged();
  emit dirtyChanged(true);
  return true;
}
bool ItemEditSession::commit(QString *error) {
  if (!working) {
    if (error)
      *error = tr("尚未选择试剂。");
    return false;
  }
  SaveResult result;
  if (!repository->save(base.value_or(ItemPo{}), *working, result, error))
    return false;
  base = result.document;
  working = std::move(result.document);
  emit committed(result.assignedIds);
  emit itemChanged();
  emit dirtyChanged(false);
  return true;
}
void ItemEditSession::discard() {
  working = base;
  emit itemChanged();
  emit dirtyChanged(false);
}
void ItemEditSession::clear() {
  base.reset();
  working.reset();
  emit itemChanged();
  emit dirtyChanged(false);
}
