// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPCharacterStructs.h"


void FROPMoveMontageRepInfo::Reset()
{
    Montage = nullptr;
    PlayRate = 1.f;
    StopBlendOutTime = -1.f;
    OpeningSection = NAME_None;
}