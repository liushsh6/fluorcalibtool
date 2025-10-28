#ifndef ALG_CURVEFITTING_H
#define ALG_CURVEFITTING_H

#include "BaseType.h"

/*******************************************************************
// 函 数 名： oneCurveFit
// 功    能： 单曲线定标
********************************************************************/
bool oneCurveFit(CCalInput *CalInput, CCalOutput *CalOutput);

bool oneCheckData(CCalInput *CalInput, CCalOutput *CalOutput);

bool oneDataInit(CCalInput *CalInput, CCalOutput *CalOutput);

bool oneDataProcess(CCalInput *CalInput, CCalOutput *CalOutput);

bool oneGetParaWithPoints(CCalInput *CalInput, CCalOutput *CalOutput);

bool oneCheckRst(CCalInput *CalInput, CCalOutput *CalOutput);

bool onePrintInput(CCalInput *CalInput, CCalOutput *CalOutput);

#endif