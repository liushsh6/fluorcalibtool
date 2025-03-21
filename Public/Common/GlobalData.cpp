#include "GlobalData.h"

GlobalData::GlobalData() {}

void GlobalData::setItemGroup(ItemGroupPtr ptr) { m_igPtr = ptr; }

ItemGroupPtr GlobalData::getItemGroup() { return m_igPtr; }

MainWindow *GlobalData::mainWindow() { return m_win; }

void GlobalData::setMainWindow(MainWindow *win) { m_win = win; }
