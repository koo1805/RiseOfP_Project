// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGMMainMenu.h"
#include <Player/Controller/ROPPCMainMenu.h>
#include <Player/HUD/ROPHUDMainMenu.h>

AROPGMMainMenu::AROPGMMainMenu()
{
    PlayerControllerClass = AROPPCMainMenu::StaticClass();
    HUDClass = AROPHUDMainMenu::StaticClass();
}
