// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMaterialVaryingData.h"

float FROPMaterialVaryingScalar::Evaluate(float Time) const
{
    const FRichCurve* Curve = CurveValue.GetRichCurveConst();
    return Curve && Curve->GetNumKeys() > 0 ? Curve->Eval(Time) : Value;
}

FLinearColor FROPMaterialVaryingColor::Evaluate(float Time) const
{
    FLinearColor Result = Value;
    float* Channels[4] = { &Result.R, &Result.G, &Result.B, &Result.A };
    for (int32 ChannelIndex = 0; ChannelIndex < 4; ++ChannelIndex)
    {
        const FRichCurve& Curve = CurveValue.ColorCurves[ChannelIndex];
        if (Curve.GetNumKeys() > 0)
        {
            *Channels[ChannelIndex] = Curve.Eval(Time);
        }
    }
    return Result;
}
