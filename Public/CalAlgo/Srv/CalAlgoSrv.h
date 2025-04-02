#ifndef PUB_CALALGO_SRV_CALALGOSRV_H
#define PUB_CALALGO_SRV_CALALGOSRV_H

#include <memory>

#include "CalAlgo/Abs/ICalAlgo.h"
#include "Utils/Singleton.h"

class CalAlgoSrv : public Singleton<CalAlgoSrv> {
 public:
  friend class Singleton<CalAlgoSrv>;

  bool reset(ECalibrateMethod calMethod,
             const std::vector<std::pair<double, double>>& calibRCVect);

  bool reset(ECalibrateMethod calMethod, const std::vector<double>& paramVect);

  /** attention: Static variables, thread unsafe **/
  std::shared_ptr<ICalAlgo> operator->();

  /** attention: Static variables, thread unsafe **/
  std::shared_ptr<ICalAlgo> ptr();

 private:
  CalAlgoSrv();
  CalAlgoSrv(const CalAlgoSrv&) = delete;
  CalAlgoSrv& operator=(const CalAlgoSrv&) = delete;

  bool create(ECalibrateMethod calMethod);

 private:
  std::shared_ptr<ICalAlgo> m_ptr;
};

#define CalAlgoSrvInst CalAlgoSrv::instance()

#endif  // PUB_CALALGO_SRV_CALALGOSRV_H
