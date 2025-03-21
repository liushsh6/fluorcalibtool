#ifndef GLOBALDATA_H
#define GLOBALDATA_H

#include "Database/Po/ItemGroupPo.h"
#include "MainWindow.h"
#include "Public/Utils/Singleton.h"

class GlobalData : public Singleton<GlobalData> {
  friend class Singleton<GlobalData>;

 private:
  GlobalData();

 public:
  void setItemGroup(ItemGroupPtr ptr);
  ItemGroupPtr getItemGroup();

  MainWindow *mainWindow();
  void setMainWindow(MainWindow *win);

 private:
  MainWindow *m_win;
  ItemGroupPtr m_igPtr;
};

#endif  // GLOBALDATA_H
