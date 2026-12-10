# Logistics: every function (MC1-211 groundwork)

Generated from `docs/symbols.csv` and `analysis-output/mcx.asm` (see [logistics.md](logistics.md)). Callers are the functions that call it directly,
`vtable` means the exe's data holds its address (a virtual method or a table), `taken` an address pushed as a value (a callback). The last column is the story of the split, or `ported`.

## `logistics.cpp`: 169 functions, 96.9 KB, 1 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x6e7910 | 1 | logisticsCallback |  | L8 |
| 0x6e7920 | 39 | CompareLogMechIDs |  | L8 |
| 0x6e7950 | 39 | CompareLogVehicleIDs |  | L8 |
| 0x6e7980 | 13 | InventoryList::InventoryList | LogMechList::addMech, Logistics::init, Logistics::setUpMPPurchasing +7 | L8 |
| 0x6e7990 | 338 | InventoryList::loadDescription | InventoryList::addItem, Logistics::setUpMPPurchasing, Logistics::setUpPurchasing +3 | L8 |
| 0x6e7af0 | 129 | InventoryList::createStat | MechSellCallback, CompInventoryBlock::handleEvent, LogMechList::addMech +10 | L8 |
| 0x6e7b80 | 37 | InventoryList::getItemInfo | MechSellCallback, InventoryList::loadDescription, MissionLogisticsBridge::logisticsStartingFitWriter +11 | L8 |
| 0x6e7bb0 | 67 | InventoryList::addCountToItem | Logistics::setUpOldPurchasing, Logistics::loadCampaign | L8 |
| 0x6e7c00 | 26 | InventoryList::operator_new | LogMechList::addMech, Logistics::init, Logistics::setUpMPPurchasing +7 | L8 |
| 0x6e7c20 | 26 | InventoryList::operator_delete | LogMechList::replaceMech, LogMechList::deleteMech, Logistics::destroy +8 | L8 |
| 0x6e7c40 | 156 | InventoryList::destroy | LogMechList::replaceMech, LogMechList::deleteMech, Logistics::destroy +8 | L8 |
| 0x6e7ce0 | 894 | InventoryList::addItem | MechSellCallback, CompInventoryBlock::handleEvent, LogMechList::addMech +10 | L8 |
| 0x6e80a0 | 296 | InventoryList::removeItem | RefitItemCallback, MechRepairBlock::setUpItemDragIcon | L8 |
| 0x6e81d0 | 49 | InventoryList::getItemStatIndex | LogMechList::addMech | L8 |
| 0x6e8210 | 71 | InventoryList::getItemStatID |  | L8 |
| 0x6e8260 | 38 | InventoryList::getIndexFromMasterID | MechSellCallback, Logistics::setUpMPPurchasing, Logistics::setUpPurchasing +4 | L8 |
| 0x6e8290 | 44 | InventoryList::getMasterIDFromIndex | InventoryList::sortRange, InventoryList::sortName, MechRepairBlock::sortWeaponList +2 | L8 |
| 0x6e82c0 | 93 | InventoryList::getMasterID |  | L8 |
| 0x6e8320 | 94 | InventoryList::getFacing | MissionLogisticsBridge::logisticsMechProfileWriter | L8 |
| 0x6e8380 | 98 | InventoryList::getAmount |  | L8 |
| 0x6e83f0 | 44 | InventoryList::getItemName |  | L8 |
| 0x6e8420 | 44 | InventoryList::getItemCount | MissionLogisticsBridge::logisticsStartingFitWriter, MissionLogisticsBridge::logisticsSaveGame | L8 |
| 0x6e8450 | 100 | InventoryList::hitItem | LogMechList::addMech, PurMechList::addMech | L8 |
| 0x6e84c0 | 100 | InventoryList::setStatLoc | PurMechList::addMech | L8 |
| 0x6e8530 | 167 | InventoryList::getBinaryData | LogMechList::getMechSize, LogMechList::getBinaryData, LogVehicleList::getVehicleSize +1 | L8 |
| 0x6e85e0 | 1126 | InventoryList::sortRange |  | L8 |
| 0x6e8a70 | 1317 | InventoryList::sortName |  | L8 |
| 0x6e8fc0 | 16 | LogWarriorList::LogWarriorList | Logistics::init, Logistics::initializeMultiplayer | L7 |
| 0x6e8fd0 | 34 | LogWarriorList::destroy | Logistics::destroyMultiplayer, Logistics::destroy, Logistics::loadCampaign | L7 |
| 0x6e9000 | 128 | LogWarriorList::addWarrior | Logistics::loadQuickStart, Logistics::loadCampaign, Logistics::prepareScenario +2 | L7 |
| 0x6e9080 | 1433 | LogWarriorList::replaceWarrior | Logistics::loadCampaign | L7 |
| 0x6e9620 | 136 | LogWarriorList::addWarrior | Logistics::loadCampaign | L7 |
| 0x6e96b0 | 3475 | LogWarriorList::addWarrior | LogWarriorList::addWarrior, LogWarriorList::addWarrior | L7 |
| 0x6ea4a0 | 196 | LogWarriorList::addWarrior | LogWarriorList::addWarrior, Logistics::loadCampaign | L7 |
| 0x6ea570 | 93 | LogWarriorList::extractWarrior | Logistics::loadCampaign | L7 |
| 0x6ea5d0 | 82 | LogWarriorList::heal | Logistics::loadCampaign | L7 |
| 0x6ea630 | 35 | LogWarriorList::removeWarriorAtIndex | LogWarriorList::destroy | L7 |
| 0x6ea660 | 47 | LogWarriorList::removeWarrior | PilotSellCallback, Logistics::loadCampaign, Logistics::RemoveForceAtDropSlot | L7 |
| 0x6ea690 | 300 | LogWarriorList::deleteWarrior | LogWarriorList::removeWarriorAtIndex, LogWarriorList::removeWarrior | L7 |
| 0x6ea7c0 | 4 | LogWarriorList::getWarriorCount |  | L7 |
| 0x6ea7d0 | 41 | LogWarriorList::getWarriorSize | LogWarriorList::saveWarriorBinary | L7 |
| 0x6ea800 | 76 | LogWarriorList::getWarriorProfile | Logistics::prepareScenario | L7 |
| 0x6ea850 | 79 | LogWarriorList::getWarriorBrain | Logistics::prepareScenario | L7 |
| 0x6ea8a0 | 39 | LogWarriorList::getID | LogWarriorList::saveWarriorBinary, Logistics::prepareScenario | L7 |
| 0x6ea8d0 | 282 | LogWarriorList::getBinaryData | LogWarriorList::saveWarriorBinary | L7 |
| 0x6ea9f0 | 49 | LogWarriorList::saveWarriorText | Logistics::prepareScenario | L7 |
| 0x6eaa30 | 56 | LogWarriorList::getWarriorInfo | MechBriefBlock::drawBackground, LogWarriorList::reorder, LogMech::calcPilotModifier +12 | L7 |
| 0x6eaa70 | 33 | LogWarriorList::getWarriorIndex | Logistics::prepareMultiplayerScenario | L7 |
| 0x6eaaa0 | 93 | LogWarriorList::exists | Logistics::setUpMPPurchasing | L7 |
| 0x6eab00 | 321 | LogWarriorList::saveWarriorBinary |  | L7 |
| 0x6eac50 | 52 | LogWarriorList::setDeployed | MechBriefBlock::handleEvent | L7 |
| 0x6eac90 | 406 | LogWarriorList::reorder |  | L7 |
| 0x6eae30 | 16 | LogMechList::LogMechList | Logistics::init, Logistics::initializeMultiplayer | L6 |
| 0x6eae40 | 26 | LogMechList::operator_new | Logistics::init, Logistics::initializeMultiplayer | L6 |
| 0x6eae60 | 26 | LogMechList::operator_delete | Logistics::destroyMultiplayer, Logistics::destroy | L6 |
| 0x6eae80 | 34 | LogMechList::destroy | Logistics::destroyMultiplayer, Logistics::destroy, Logistics::loadCampaign | L6 |
| 0x6eaeb0 | 41 | LogMechList::getMechIndex | MechSellCallback, MechBriefBlock::handleEvent, MechBriefBlock::drawBackground +1 | L6 |
| 0x6eaee0 | 176 | LogMech::calcPilotModifier | LogMechList::addMech, Logistics::loadCampaign, Logistics::setPilot +1 | L6 |
| 0x6eaf90 | 75 | LogVehicle::calcVehicleCost | LogVehicleList::addVehicle | L7 |
| 0x6eafe0 | 342 | LogMech::calcMechCost | MechInventoryBlock::handleEvent | L6 |
| 0x6eb140 | 94 | LogMech::calcBR | CompInventoryBlock::handleEvent, LogMechList::addMech, MechRepairBlock::handleEvent +2 | L6 |
| 0x6eb1a0 | 994 | LogMech::placeItem | MissionLogisticsBridge::logisticsMechProfileWriter | L6 |
| 0x6eb5b0 | 81 | LogMech::getWeaponLarge | LogMech::placeItem, LogMech::getLargeWeaponCount, LogMech::getSmallWeaponCount | L6 |
| 0x6eb610 | 63 | LogMech::getLargeWeaponCount | LogMech::placeItem | L6 |
| 0x6eb650 | 112 | LogMech::getSmallWeaponCount | LogMech::placeItem | L6 |
| 0x6eb6c0 | 160 | LogMechList::addMech | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing, Logistics::loadQuickStart +4 | L6 |
| 0x6eb760 | 440 | LogMechList::replaceMech | Logistics::loadCampaign | L6 |
| 0x6eb920 | 144 | LogMechList::addMech | LogMechList::replaceMech, Logistics::loadCampaign | L6 |
| 0x6eb9b0 | 6611 | LogMechList::addMech | LogMechList::addMech, LogMechList::addMech | L6 |
| 0x6ed460 | 83 | LogMechList::addMech | Logistics::loadCampaign | L6 |
| 0x6ed4c0 | 100 | LogMechList::extractMech | Logistics::loadCampaign | L6 |
| 0x6ed530 | 59 | LogMechList::removeMech | MechSellCallback, LogMechList::destroy | L6 |
| 0x6ed570 | 55 | LogMechList::removeMech | Logistics::RemoveForceAtDropSlot | L6 |
| 0x6ed5b0 | 477 | LogMechList::deleteMech | LogMechList::removeMech, LogMechList::removeMech | L6 |
| 0x6ed790 | 364 | LogMech::loadDescription | LogMechList::addMech | L6 |
| 0x6ed900 | 4 | LogMechList::getMechCount | PilotInventoryBlock::handleEvent, LogWarriorList::reorder, Logistics::setPilot +7 | L6 |
| 0x6ed910 | 62 | LogMechList::getMechSize | LogMechList::saveMechBinary | L6 |
| 0x6ed950 | 49 | LogMechList::getMechPilotIndex | Logistics::prepareScenario | L6 |
| 0x6ed990 | 59 | LogMechList::getMechInfo | PilotInventoryBlock::handleEvent, CompInventoryBlock::handleEvent, BriefingScreen::mpCalcTonnages +8 | L6 |
| 0x6ed9d0 | 168 | LogMechList::getBinaryData | LogMechList::saveMechBinary | L6 |
| 0x6eda80 | 54 | LogMechList::saveMechText | Logistics::prepareScenario | L6 |
| 0x6edac0 | 297 | LogMechList::saveMechBinary |  | L6 |
| 0x6edbf0 | 197 | MyGetUserName | Logistics::init, ShowModemScreen, ShowSerialScreen +1 | L26 |
| 0x6edcc0 | 9794 | Logistics::init | Mission::init, Mission::EndScenario | L26 |
| 0x6f05a0 | 1381 | Logistics::initializeMultiplayer | handleAppStart, Logistics::HandleDeployForceMessage, StartMissionCallback | M2 |
| 0x6f0b10 | 70 | Logistics::SetupSlotsForMultiplayer | Logistics::initializeMultiplayer | M2 |
| 0x6f0b60 | 556 | Logistics::destroyMultiplayer | handleLocalPlayerRemoved, Logistics::destroy, Logistics::setUpMainScreen +2 | M2 |
| 0x6f0d90 | 3210 | Logistics::destroy | Mission::destroy, Mission::StartScenario | L15 |
| 0x6f1a20 | 87 | Logistics::showLogScreen | handleLocalPlayerRemoved, Logistics::init, Logistics::setUpMainScreen +11 | L13 |
| 0x6f1a80 | 309 | Logistics::setUpMainScreen | BriefingScreen::handleEvent, Cancel, DoExit +2 | L13 |
| 0x6f1bc0 | 1203 | Logistics::setUpCampaignPurchasing | Logistics::loadCampaign | L14 |
| 0x6f2080 | 2071 | Logistics::setUpMPPurchasing | Logistics::loadCampaign | M2 |
| 0x6f28a0 | 2329 | Logistics::setUpPurchasing | Logistics::setUpCampaignPurchasing | L14 |
| 0x6f31c0 | 1458 | Logistics::setUpOldPurchasing | Logistics::loadCampaign | L14 |
| 0x6f3780 | 1178 | Logistics::setUpPurchaseScreen | BriefingScreen::handleEvent, ReturnToGame, SaveWorkedCallback +1 | L13 |
| 0x6f3c30 | 389 | Logistics::drawScreenButtons | BriefingScreen::handleEvent, Logistics::setUpPurchaseScreen, Logistics::setUpBriefingScreen +3 | L13 |
| 0x6f3dc0 | 1483 | Logistics::setUpBriefingScreen | handleAppStart, Logistics::processCheatCode, NewCampaign +8 | L13 |
| 0x6f4390 | 84 | Logistics::setUpSessionScreen | handleAppSwitchScreen, BackToSession, BackToSessionBool | L13 |
| 0x6f43f0 | 1207 | Logistics::setUpRepairScreen | BriefingScreen::handleEvent, ReturnToGame, SaveWorkedCallback +1 | L13 |
| 0x6f48c0 | 1269 | Logistics::loadQuickStart | Logistics::loadCampaign | L14 |
| 0x6f4dc0 | 19 | Logistics::saveCampaign | Logistics::loadCampaign, Logistics::prepareScenario, SaveGameCallback | L10 |
| 0x6f4de0 | 7541 | Logistics::loadCampaign | handleAppStart, Logistics::processCheatCode, NewCampaign +4 | L14 |
| 0x6f6b60 | 17078 | Logistics::prepareScenario | Mission::StartScenario | L27, L28 |
| 0x6fae20 | 227 | Logistics::setPilot | PilotInventoryBlock::handleEvent, Logistics::loadQuickStart, MechRepairBlock::handleEvent | L8 |
| 0x6faf10 | 363 | Logistics::reorderMechs | MechSellCallback, MechInventoryBlock::handleEvent, MechRepairBlock::handleEvent +1 | L8 |
| 0x6fb080 | 354 | Logistics::reorderVehicles | VehicleSellCallback, VehicleInventoryBlock::handleEvent, VehicleRepairBlock::handleEvent +1 | L8 |
| 0x6fb1f0 | 493 | Logistics::reorderWarriors | PilotSellCallback, PilotInventoryBlock::handleEvent, MechRepairBlock::handleEvent +2 | L8 |
| 0x6fb3e0 | 55 | Logistics::shiftPilots | PilotSellCallback, PilotInventoryBlock::handleEvent, Logistics::loadCampaign +2 | L8 |
| 0x6fb420 | 256 | Logistics::requiredAssigned | BriefingScreen::drawTonnageBar, BriefingScreen::handleEvent | L8 |
| 0x6fb520 | 16 | LogVehicleList::LogVehicleList | Logistics::init, Logistics::initializeMultiplayer | L7 |
| 0x6fb530 | 26 | LogVehicleList::operator_new | Logistics::init, Logistics::initializeMultiplayer | L7 |
| 0x6fb550 | 26 | LogVehicleList::operator_delete | Logistics::destroyMultiplayer, Logistics::destroy | L7 |
| 0x6fb570 | 34 | LogVehicleList::destroy | Logistics::destroyMultiplayer, Logistics::destroy, Logistics::loadCampaign | L7 |
| 0x6fb5a0 | 41 | LogVehicleList::getVehicleIndex | VehicleSellCallback, MechBriefBlock::handleEvent, MechBriefBlock::drawBackground | L7 |
| 0x6fb5d0 | 159 | LogVehicleList::addVehicle | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing, Logistics::loadQuickStart +4 | L7 |
| 0x6fb670 | 5 | LogVehicleList::replaceVehicle |  | L7 |
| 0x6fb680 | 138 | LogVehicleList::addVehicle | Logistics::loadCampaign | L7 |
| 0x6fb710 | 3039 | LogVehicleList::addVehicle | LogVehicleList::addVehicle, LogVehicleList::addVehicle | L7 |
| 0x6fc380 | 59 | LogVehicleList::removeVehicle | VehicleSellCallback, LogVehicleList::destroy | L7 |
| 0x6fc3c0 | 55 | LogVehicleList::removeVehicle | Logistics::loadCampaign, Logistics::RemoveForceAtDropSlot | L7 |
| 0x6fc400 | 288 | LogVehicleList::deleteVehicle | LogVehicleList::removeVehicle, LogVehicleList::removeVehicle | L7 |
| 0x6fc520 | 59 | LogVehicleList::getVehicleInfo | BriefingScreen::mpCalcTonnages, BriefingScreen::calcTonnages, MechBriefBlock::handleEvent +2 | L7 |
| 0x6fc560 | 4 | LogVehicleList::getVehicleCount | BriefingScreen::setUpDeploy, RepairScreen::addMechToList, RepairScreen::addVehicleToList +4 | L7 |
| 0x6fc570 | 62 | LogVehicleList::getVehicleSize | LogVehicleList::saveVehicleBinary | L7 |
| 0x6fc5b0 | 168 | LogVehicleList::getBinaryData | LogVehicleList::saveVehicleBinary | L7 |
| 0x6fc660 | 56 | LogVehicleList::saveVehicleText | Logistics::prepareScenario | L7 |
| 0x6fc6a0 | 300 | LogVehicleList::saveVehicleBinary |  | L7 |
| 0x6fc7d0 | 54 | DragIcon::display | vtable | L8 |
| 0x6fc810 | 1620 | Logistics::getCurrentMission | Logistics::loadCampaign, Mission::SetupNextSegment, Mission::run +1 | L13 |
| 0x6fce70 | 543 | Logistics::transition | Logistics::setUpPurchaseScreen, Logistics::setUpBriefingScreen, Logistics::setUpRepairScreen | L13 |
| 0x6fd090 | 357 | Logistics::darken | PilotInventoryBlock::drawBackground, CompInventoryBlock::handleEvent, MechBriefBlock::drawBackground +6 | L8 |
| 0x6fd200 | 141 | Logistics::reIndexInventory | LogInvScreen::createCompInvBlock, MechRepairBlock::handleEvent | L8 |
| 0x6fd290 | 108 | LogWarrior::calcRank | LogWarriorList::replaceWarrior, LogWarriorList::addWarrior | L7 |
| 0x6fd300 | 364 | LogWarrior::loadDescription | LogWarriorList::addWarrior | L7 |
| 0x6fd470 | 364 | LogVehicle::loadDescription | LogVehicleList::addVehicle | L7 |
| 0x6fd5e0 | 605 | Logistics::FindMPMechList | Logistics::HandleDeployForceMessage, Logistics::RemoveForceAtDropSlot | M2b |
| 0x6fd870 | 93 | Logistics::FindMPVehicleList | Logistics::HandleDeployForceMessage, Logistics::RemoveForceAtDropSlot | M2b |
| 0x6fd8d0 | 41 | Logistics::addReorderPilotIndexes |  | L8 |
| 0x6fd900 | 44 | Logistics::removeReorderPilotIndexes |  | L8 |
| 0x6fd930 | 3 | Logistics::addReorderPilotIndexes |  | L8 |
| 0x6fd940 | 3 | Logistics::removeReorderPilotIndexes |  | L8 |
| 0x6fd950 | 367 | Logistics::AddMechFromNetworkMessage | Logistics::HandleDeployForceMessage | M2b |
| 0x6fdac0 | 268 | Logistics::AddVehicleFromNetworkMessage | Logistics::HandleDeployForceMessage | M2b |
| 0x6fdbd0 | 606 | Logistics::HandleDeployForceMessage | MultiPlayerApplicationCallback | M2b |
| 0x6fde30 | 54 | Logistics::HandleRemoveForceMessage | MultiPlayerApplicationCallback | M2b |
| 0x6fde70 | 500 | Logistics::RemoveForceAtDropSlot | Logistics::HandleRemoveForceMessage | M2b |
| 0x6fe070 | 235 | Logistics::HandleChatMessage | LogisticsChatCallback | M2b |
| 0x6fe160 | 89 | Logistics::SendRemoveForceMessage | MechBriefBlock::handleEvent, MechRepairBlock::undeployMech | M2b |
| 0x6fe1c0 | 364 | Logistics::SendAddMechMessage | MechBriefBlock::handleEvent, Logistics::loadQuickStart | M2b |
| 0x6fe330 | 250 | Logistics::SendAddVehicleMessage | MechBriefBlock::handleEvent, Logistics::loadQuickStart | M2b |
| 0x6fe430 | 28 | CancelBool | taken: MultiPlayer::playerLeftGame, LostPlayerHandler | M3 |
| 0x6fe450 | 11 | BackToSession |  | M3 |
| 0x6fe460 | 11 | BackToSessionBool |  | M3 |
| 0x6fe470 | 252 | LostPlayerHandler | Logistics::handleLostPlayer, taken: Logistics::handleLostPlayer | M2b |
| 0x6fe570 | 211 | Logistics::handleLostPlayer | MultiPlayer::playerLeftGame | M2b |
| 0x6fe650 | 27 | LogisticsChatCallback | taken: Logistics::initializeMultiplayer, SessionScreen::activate +1 | M2b |
| 0x6fe670 | 44 | Logistics::handlePrepareScenarioMessage | MultiPlayerApplicationCallback, MultiPlayer::sendPrepareScenario | M2b |
| 0x6fe6a0 | 4972 | Logistics::prepareMultiplayerScenario | Logistics::prepareScenario | M2 |
| 0x6ffa10 | 26 | DropSlot::operator_new | Logistics::initializeMultiplayer | L8 |
| 0x6ffa30 | 26 | DropSlot::operator_delete |  | L8 |
| 0x6ffa50 | 1526 | Logistics::processCheatCode | BriefingScreen::handleEvent, PurchaseScreen::handleEvent, RepairScreen::handleEvent | L10 |
| 0x700070 | 428 | MPPlayerLights::init | SessionScreen::activate, vtable | M2b |
| 0x700220 | 185 | MPPlayerLights::destroy | ??_GMPPlayerLights@@UAEPAXI@Z, vtable | M2b |
| 0x7002e0 | 45 | MPPlayerLights::setNumPlayers | SessionScreen::activate | M2b |
| 0x700310 | 30 | MPPlayerLights::setPlayerID | SessionScreen::activate | M2b |
| 0x700330 | 128 | MPPlayerLights::setPlayerStatus | handleAppPlayerCheckIn, handleAppReadyForBattle, SessionScreen::activate +3 | M2b |
| 0x7003b0 | 615 | MPPlayerLights::draw | vtable | M2b |
| 0x700620 | 160 | MPPlayerLights::handleEvent | vtable | M2b |
| 0x7006c0 | 47 | Ticker::~Ticker | ??_GTicker@@UAEPAXI@Z | ported |

## `logistics/mrblock.cpp`: 51 functions, 36.9 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x715d80 | 381 | RefitItemCallback | taken: MechRepairBlock::handleEvent | L19 |
| 0x715f20 | 604 | MechRepairBlock::init | LogMechList::addMech | L19 |
| 0x716180 | 284 | MechRepairBlock::destroy | ??_GMechRepairBlock@@UAEPAXI@Z, vtable | L20 |
| 0x7162a0 | 161 | MechRepairBlock::undeployMech | CompInventoryBlock::handleEvent, MechRepairBlock::handleEvent | L20 |
| 0x716350 | 11816 | MechRepairBlock::handleEvent | vtable | L21 |
| 0x7191b0 | 1151 | MechRepairBlock::drawBackground | Logistics::processCheatCode, RepairScreen::selectMech, RepairScreen::selectVehicle +4 | L19 |
| 0x719630 | 1046 | MechRepairBlock::drawButtons | RepairScreen::drawBackground, MechRepairBlock::handleEvent, MechRepairBlock::setUpItemDragIcon | L19 |
| 0x719a50 | 822 | MechRepairBlock::drawDamageDiagram | MechRepairBlock::handleEvent | L19 |
| 0x719db0 | 1463 | MechRepairBlock::drawBR | PilotInventoryBlock::handleEvent, MechRepairBlock::handleEvent, MechRepairBlock::setUpItemDragIcon | L19 |
| 0x71a370 | 18 | MechRepairBlock::drawArmorSlider | MechRepairBlock::handleEvent | L20 |
| 0x71a390 | 1194 | MechRepairBlock::drawSlider | MechRepairBlock::drawArmorSlider, MechRepairBlock::drawInternalSlider, MechRepairBlock::drawEngineSlider | L19 |
| 0x71a840 | 18 | MechRepairBlock::drawInternalSlider | MechRepairBlock::handleEvent | L20 |
| 0x71a860 | 18 | MechRepairBlock::drawEngineSlider | MechRepairBlock::handleEvent | L20 |
| 0x71a880 | 35 | MechRepairBlock::draw | vtable | L20 |
| 0x71a8b0 | 355 | MechRepairBlock::drawInventory | MechRepairBlock::handleEvent, MechRepairBlock::draw, MechRepairBlock::setUpItemDragIcon | L19 |
| 0x71aa20 | 778 | LogMech::calcStatus | Logistics::HandleDeployForceMessage, MechRepairBlock::setBar | L6 |
| 0x71ad30 | 878 | MechRepairBlock::setBar | MechRepairBlock::handleEvent, MechRepairBlock::setPilotStats, MechRepairBlock::setUpItemDragIcon | L20 |
| 0x71b0a0 | 177 | MechRepairBlock::setEngineSlider | Logistics::processCheatCode, MechRepairBlock::init, MechRepairBlock::handleEvent | L20 |
| 0x71b170 | 101 | MechRepairBlock::setInternalSlider | Logistics::processCheatCode, MechRepairBlock::init, MechRepairBlock::handleEvent | L20 |
| 0x71b1e0 | 280 | MechRepairBlock::setArmorSlider | Logistics::processCheatCode, MechRepairBlock::init, MechRepairBlock::handleEvent | L20 |
| 0x71b300 | 209 | MechRepairBlock::clearPilot | Logistics::setPilot | L20 |
| 0x71b3e0 | 725 | MechRepairBlock::setPilotStats | Logistics::setPilot, MechRepairBlock::handleEvent | L20 |
| 0x71b6d0 | 48 | Logistics::drawPilotSkillBar | PilotInventoryBlock::handleEvent, MechRepairBlock::setPilotStats | L8 |
| 0x71b700 | 568 | Logistics::drawPilotSkillBar | Logistics::drawPilotSkillBar, PilotPurchaseBlock::handleEvent | L8 |
| 0x71b940 | 337 | MechRepairBlock::setPilotHealth | Logistics::setPilot, MechRepairBlock::handleEvent | L20 |
| 0x71baa0 | 1 | MechRepairBlock::setMechStats |  | L20 |
| 0x71bab0 | 1170 | MechRepairBlock::setWeaponLists | MechRepairBlock::setInventory | L20 |
| 0x71bf50 | 320 | MechRepairBlock::sortWeaponList | MechRepairBlock::setWeaponLists | L20 |
| 0x71c090 | 91 | MechRepairBlock::getInvItem | MechRepairBlock::getItemFromScrollPane | L20 |
| 0x71c0f0 | 1023 | MechRepairBlock::repairArmor | Logistics::processCheatCode, MechRepairBlock::handleEvent | L20 |
| 0x71c510 | 891 | MechRepairBlock::repairInternal | Logistics::processCheatCode, MechRepairBlock::handleEvent | L20 |
| 0x71c8b0 | 3093 | MechRepairBlock::setInventory | CompInventoryBlock::handleEvent, MechRepairBlock::handleEvent, BriefingBox::init +2 | L20 |
| 0x71d4d0 | 71 | VehicleRepairBlock::init | LogVehicleList::addVehicle | L22 |
| 0x71d520 | 5 | VehicleRepairBlock::destroy | ??_GVehicleRepairBlock@@UAEPAXI@Z, vtable | L22 |
| 0x71d530 | 2153 | VehicleRepairBlock::handleEvent | vtable | L22 |
| 0x71ddc0 | 288 | VehicleRepairBlock::drawDamageDiagram | VehicleRepairBlock::drawBackground | L22 |
| 0x71df00 | 1284 | VehicleRepairBlock::drawBackground | RepairScreen::selectMech, RepairScreen::selectVehicle, RepairScreen::addVehicleToList +3 | L22 |
| 0x71e410 | 639 | VehicleRepairBlock::setBar | VehicleRepairBlock::drawBackground | L22 |
| 0x71e690 | 1 | VehicleRepairBlock::setPilotStats |  | L22 |
| 0x71e6a0 | 3 | VehicleRepairBlock::setPilotHealth |  | L22 |
| 0x71e6b0 | 1 | VehicleRepairBlock::clearPilot |  | L22 |
| 0x71e6c0 | 186 | BriefingBox::init | LogMechList::addMech, LogVehicleList::addVehicle | L11 |
| 0x71e780 | 38 | BriefingBox::destroy | ??_GBriefingBox@@UAEPAXI@Z, vtable | L11 |
| 0x71e7b0 | 1008 | BriefingBox::drawBackground | MechBriefBlock::handleEvent, Logistics::setUpBriefingScreen | L11 |
| 0x71eba0 | 1 | BriefingBox::drawVehicleBackground |  | L11 |
| 0x71ebb0 | 1 | BriefingBox::display | vtable | L11 |
| 0x71ebc0 | 71 | BriefingBox::handleEvent | vtable | L11 |
| 0x71ec10 | 290 | BriefingBox::draw | vtable | L11 |
| 0x71ed40 | 243 | MechRepairBlock::getItemFromScrollPane | MechRepairBlock::handleEvent | L20 |
| 0x71ee40 | 1433 | MechRepairBlock::setUpItemDragIcon | MechRepairBlock::handleEvent | L20 |
| 0x71f3e0 | 5 | MechRepairBlock::DebugFunction1 | MechRepairBlock::handleEvent | L20 |

## `logistics/purchase.cpp`: 54 functions, 31.6 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x71f3f0 | 291 | checkMaxUnits | MechPurchaseBlock::handleEvent, VehiclePurchaseBlock::handleEvent | L24b |
| 0x71f520 | 323 | checkNumUnits | MechPurchaseCallback, VehiclePurchaseCallback | L24b |
| 0x71f670 | 237 | MechPurchaseCallback | taken: MechPurchaseBlock::handleEvent | L24b |
| 0x71f760 | 306 | PilotPurchaseCallback | taken: PilotPurchaseBlock::handleEvent | L24b |
| 0x71f8a0 | 399 | CompPurchaseCallback | taken: CompPurchaseBlock::handleEvent | L24b |
| 0x71fa30 | 188 | VehiclePurchaseCallback | taken: VehiclePurchaseBlock::handleEvent | L24b |
| 0x71faf0 | 12 | PurMechList::PurMechList | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing | L23 |
| 0x71fb00 | 14 | PurMechList::init | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing, PurMechList::PurMechList | L23 |
| 0x71fb10 | 253 | PurMechList::destroy | Logistics::destroy, Logistics::setUpMPPurchasing, Logistics::setUpPurchasing +1 | L23 |
| 0x71fc10 | 3523 | PurMechList::addMech | PurMechList::addMech | L23 |
| 0x7209e0 | 273 | PurMechList::addMech | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing | L23 |
| 0x720b40 | 253 | PurMechList::modMech | Logistics::setUpOldPurchasing | L23 |
| 0x720c40 | 5 | PurMechList::removeMech |  | L23 |
| 0x720c50 | 43 | PurMechList::getMechInfo | MissionLogisticsBridge::logisticsStartingFitWriter, MissionLogisticsBridge::logisticsSaveGame, PurMechList::modMech | L23 |
| 0x720c80 | 4 | PurMechList::getMechCount | LogInvScreen::createPurVehiclePane | L23 |
| 0x720c90 | 102 | MechPurchaseBlock::init | PurMechList::addMech | L23 |
| 0x720d00 | 203 | MechPurchaseBlock::destroy | ??_GMechPurchaseBlock@@UAEPAXI@Z, vtable | L23 |
| 0x720dd0 | 2574 | MechPurchaseBlock::handleEvent | vtable | L23 |
| 0x721800 | 1 | MechPurchaseBlock::draw | vtable | L23 |
| 0x721810 | 5407 | MechPurchaseBlock::drawBackground | LogInvScreen::createPurVehiclePane, LogInvScreen::setUpMechPurchase, MechPurchaseCallback +1 | L23 |
| 0x722d50 | 1 | MechPurchaseBlock::setBar | MechPurchaseBlock::drawBackground | L23 |
| 0x722d60 | 12 | PurVehicleList::PurVehicleList | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing | L24 |
| 0x722d70 | 14 | PurVehicleList::init | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing, PurVehicleList::PurVehicleList | L24 |
| 0x722d80 | 220 | PurVehicleList::destroy | Logistics::destroy, Logistics::setUpMPPurchasing, Logistics::setUpPurchasing +1 | L24 |
| 0x722e60 | 156 | PurVehicleList::modVehicle | Logistics::setUpOldPurchasing | L24 |
| 0x722f00 | 2131 | PurVehicleList::addVehicle | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing | L24 |
| 0x7237a0 | 5 | PurVehicleList::removeVehicle |  | L24 |
| 0x7237b0 | 43 | PurVehicleList::getVehicleInfo | MissionLogisticsBridge::logisticsStartingFitWriter, MissionLogisticsBridge::logisticsSaveGame, PurVehicleList::modVehicle | L24 |
| 0x7237e0 | 4 | PurVehicleList::getVehicleCount | LogInvScreen::createPurVehiclePane | L24 |
| 0x7237f0 | 538 | VehiclePurchaseBlock::init | PurVehicleList::addVehicle | L24 |
| 0x723a10 | 134 | VehiclePurchaseBlock::destroy | ??_GVehiclePurchaseBlock@@UAEPAXI@Z, vtable | L24 |
| 0x723aa0 | 1962 | VehiclePurchaseBlock::handleEvent | vtable | L24 |
| 0x724270 | 2370 | VehiclePurchaseBlock::drawBackground | LogInvScreen::createPurVehiclePane, VehiclePurchaseCallback | L24 |
| 0x724bc0 | 1 | VehiclePurchaseBlock::setBar |  | L24 |
| 0x724bd0 | 1130 | CompPurchaseBlock::init | InventoryList::addItem | L24b |
| 0x725040 | 5 | CompPurchaseBlock::destroy | ??_GCompPurchaseBlock@@UAEPAXI@Z, vtable | L24b |
| 0x725050 | 2022 | CompPurchaseBlock::handleEvent | vtable | L24b |
| 0x725860 | 1136 | CompPurchaseBlock::drawBackground | LogInvScreen::createPurVehiclePane, CompPurchaseCallback | L24b |
| 0x725cd0 | 58 | PilotPurchaseBlock::init | PurPilotList::addPilot | L24b |
| 0x725d10 | 15 | PilotPurchaseBlock::destroy | ??_GPilotPurchaseBlock@@UAEPAXI@Z, vtable | L24b |
| 0x725d20 | 2002 | PilotPurchaseBlock::handleEvent | vtable | L24b |
| 0x726510 | 1081 | PilotPurchaseBlock::drawBackground | LogInvScreen::createPurVehiclePane | L24b |
| 0x726960 | 100 | PurPilotList::destroy | Logistics::destroy, Logistics::setUpMPPurchasing, Logistics::setUpPurchasing +1 | L24b |
| 0x7269d0 | 1157 | PurPilotList::addPilot | Logistics::setUpMPPurchasing, Logistics::setUpPurchasing | L24b |
| 0x726ea0 | 92 | PurPilotList::removePilot |  | L24b |
| 0x726f00 | 56 | PurPilotList::setPilotStatus | PilotSellCallback, Logistics::setUpOldPurchasing, Logistics::loadCampaign +1 | L24b |
| 0x726f40 | 46 | PurPilotList::getPilotInfo | Logistics::setUpOldPurchasing, MissionLogisticsBridge::logisticsStartingFitWriter, MissionLogisticsBridge::logisticsSaveGame | L24b |
| 0x726f70 | 30 | PurPilotList::getVisiblePilotCount | LogInvScreen::removePilot | L24b |
| 0x726f90 | 422 | PurMechData::loadDescription | PurMechList::addMech, MechPurchaseBlock::drawBackground | L23 |
| 0x727140 | 90 | PurMechData::calcBR | PurMechList::addMech | L23 |
| 0x7271a0 | 163 | PurPilotData::calcRank | PurPilotList::addPilot | L24b |
| 0x727250 | 373 | PurPilotData::loadDescription | PurPilotList::addPilot | L24b |
| 0x7273d0 | 62 | PurVehicle::calcVehicleCost | PurVehicleList::addVehicle | L24 |
| 0x727410 | 364 | PurVehicleData::loadDescription | PurVehicleList::addVehicle | L24 |

## `logistics/invblock.cpp`: 31 functions, 24.3 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x6d4150 | 551 | MechSellCallback | taken: MechInventoryBlock::handleEvent | L16 |
| 0x6d4440 | 264 | PilotSellCallback | taken: PilotInventoryBlock::handleEvent | L16 |
| 0x6d4550 | 112 | CompSellCallback | taken: CompInventoryBlock::handleEvent | L17 |
| 0x6d45c0 | 151 | VehicleSellCallback | taken: VehicleInventoryBlock::handleEvent | L17 |
| 0x6d4660 | 49 | InventoryBlock::init | MechInventoryBlock::init, PilotInventoryBlock::init, VehicleInventoryBlock::init +1 | L16 |
| 0x6d46a0 | 5 | InventoryBlock::destroy | ??_GCompInventoryBlock@@UAEPAXI@Z, ??_GInventoryBlock@@UAEPAXI@Z, MechInventoryBlock::destroy +6, vtable | L16 |
| 0x6d46b0 | 61 | InventoryBlock::drawBackground | MechInventoryBlock::drawBackground, VehicleInventoryBlock::drawBackground | L16 |
| 0x6d46f0 | 1 | InventoryBlock::drawDisabled | MechInventoryBlock::draw, PilotInventoryBlock::draw | L16 |
| 0x6d4700 | 21 | InventoryBlock::enableBlock |  | L16 |
| 0x6d4720 | 74 | MechInventoryBlock::init | LogMechList::addMech | L16 |
| 0x6d4770 | 73 | MechInventoryBlock::destroy | ??_GMechInventoryBlock@@UAEPAXI@Z, vtable | L16 |
| 0x6d47c0 | 16 | MechInventoryBlock::draw | vtable | L16 |
| 0x6d47d0 | 461 | MechInventoryBlock::drawBackground | LogInvScreen::createMechInvBlock | L16 |
| 0x6d49a0 | 56 | MechInventoryBlock::deleteDiagram | MechRepairBlock::handleEvent | L16 |
| 0x6d49e0 | 444 | Logistics::drawMechBodyLoc | MechInventoryBlock::drawBackground, MechBriefBlock::drawBackground, MechRepairBlock::handleEvent | L8 |
| 0x6d4ba0 | 4984 | MechInventoryBlock::handleEvent | vtable | L16 |
| 0x6d5f60 | 187 | PilotInventoryBlock::init | LogWarriorList::addWarrior | L16 |
| 0x6d6020 | 73 | PilotInventoryBlock::destroy | ??_GPilotInventoryBlock@@UAEPAXI@Z, vtable | L16 |
| 0x6d6070 | 16 | PilotInventoryBlock::draw | vtable | L16 |
| 0x6d6080 | 680 | PilotInventoryBlock::drawBackground | LogInvScreen::createPilotInvBlock, LogInvScreen::setUpPilotInv | L16 |
| 0x6d6340 | 4250 | PilotInventoryBlock::handleEvent | vtable | L16 |
| 0x6d7410 | 527 | VehicleInventoryBlock::init | LogVehicleList::addVehicle | L17 |
| 0x6d7620 | 89 | VehicleInventoryBlock::destroy | ??_GVehicleInventoryBlock@@UAEPAXI@Z, vtable | L17 |
| 0x6d7680 | 3840 | VehicleInventoryBlock::handleEvent | vtable | L17 |
| 0x6d85a0 | 1 | VehicleInventoryBlock::draw | vtable | L17 |
| 0x6d85b0 | 460 | VehicleInventoryBlock::drawBackground | LogInvScreen::createVhclInvBlock | L17 |
| 0x6d8780 | 405 | Logistics::drawVehicleBodyLoc | VehicleInventoryBlock::drawBackground, MechBriefBlock::drawBackground, VehicleRepairBlock::handleEvent | L8 |
| 0x6d8920 | 1540 | CompInventoryBlock::init | MechSellCallback, InventoryList::addItem, MechRepairBlock::handleEvent +2 | L17 |
| 0x6d8f30 | 122 | CompInventoryBlock::destroy | ??_GCompInventoryBlock@@UAEPAXI@Z, vtable | L17 |
| 0x6d8fb0 | 4850 | CompInventoryBlock::handleEvent | vtable | L17 |
| 0x6da2c0 | 486 | CompInventoryBlock::drawBackground | CompSellCallback, CompInventoryBlock::handleEvent, LogInvScreen::createCompInvBlock +3 | L17 |

## `logistics/loggen.cpp`: 68 functions, 23.6 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x6e1400 | 87 | lTextObject::destroy | ??_GlTextObject@@UAEPAXI@Z, vtable | L2 |
| 0x6e1460 | 78 | lTextObject::draw | vtable | L2 |
| 0x6e14b0 | 97 | lTextObject::display | vtable | L2 |
| 0x6e1520 | 65 | lTextObject::setCursorPos | lTextObject::handleEvent, lTextObject::setStringBuffer | L2 |
| 0x6e1570 | 83 | lTextObject::isValid | lTextObject::handleEvent | L2 |
| 0x6e15e0 | 783 | lTextObject::handleEvent | vtable | L2 |
| 0x6e1930 | 226 | lTextObject::initBuffer | FileScrollPane::handleEvent, Logistics::init, ShowLANScreen +2 | L2 |
| 0x6e1a20 | 184 | lTextObject::setStringBuffer | FileScrollPane::handleEvent, Logistics::init, ShowModemScreen +6 | L2 |
| 0x6e1ae0 | 811 | FileScrollPane::init | GenericScreen::init, MCSplashScreen::init | L4 |
| 0x6e1e10 | 449 | FileScrollPane::destroy | ??_GFileScrollPane@@UAEPAXI@Z, vtable | L4 |
| 0x6e1fe0 | 563 | FileScrollPane::draw | vtable | L4 |
| 0x6e2220 | 239 | FileScrollPane::display | vtable | L4 |
| 0x6e2310 | 754 | FileScrollPane::handleEvent | vtable | L4 |
| 0x6e2680 | 321 | FileScrollPane::setUpSlider | vtable | L4 |
| 0x6e27d0 | 144 | FileScrollPane::getFileAtPosition | FileScrollPane::handleEvent | L4 |
| 0x6e2860 | 110 | FileScrollPane::setStartDirectory | GenericScreen::init, MCSplashScreen::init | L4 |
| 0x6e28d0 | 369 | FileScrollPane::drawFiles | FileScrollPane::draw, FileScrollPane::getAllFiles, FileScrollPane::setSelectedFile +1 | L4 |
| 0x6e2a50 | 2381 | FileScrollPane::getAllFiles | FileScrollPane::setStartDirectory, FileScrollPane::setMultiplayer, GenericScreen::ShowGUIWindow +2 | L4 |
| 0x6e33a0 | 356 | FileScrollPane::setSelectedFile | FileScrollPane::handleEvent, FileScrollPane::getAllFiles, SaveScreen +4 | L4 |
| 0x6e3510 | 46 | FileScrollPane::setMultiplayer | CancelToSession, MPLoadWorkedCallback, LoadMissionCallback | L4 |
| 0x6e3540 | 759 | GenericScreen::ShowGUIWindow | MCSplashScreen::ShowGUIWindow, vtable | L4 |
| 0x6e3840 | 453 | GenericScreen::getPaletteFromArt | GenericScreen::init, MCSplashScreen::init | L4 |
| 0x6e3a10 | 2143 | GenericScreen::init |  | L4 |
| 0x6e4310 | 197 | GenericScreen::destroy | MCSplashScreen::~MCSplashScreen, ??_GGenericScreen@@UAEPAXI@Z, MCSplashScreen::destroy, vtable | L4 |
| 0x6e43e0 | 49 | GenericScreen::handleEvent | vtable | L4 |
| 0x6e4420 | 183 | lButton::init | lDialogButton::init, lToolButton::init, vtable | L2 |
| 0x6e44e0 | 285 | lButton::destroy | ??_GlDialogButton@@UAEPAXI@Z, ??_GlButton@@UAEPAXI@Z, ??_GlToolButton@@UAEPAXI@Z +1, vtable | L2 |
| 0x6e4600 | 232 | lButton::setUpPicture | handleLocalPlayerRemoved, MultiPlayer::playerLeftGame, MechInventoryBlock::handleEvent +40 | L2 |
| 0x6e46f0 | 186 | lButton::setOverPicture | GenericScreen::init, MCSplashScreen::init, lChatInput::init +1 | L2 |
| 0x6e47b0 | 186 | lButton::setGrayPicture | GenericScreen::init, MCSplashScreen::init, SessionScreen::init | L2 |
| 0x6e4870 | 186 | lButton::setDownPicture | handleLocalPlayerRemoved, MultiPlayer::playerLeftGame, MechInventoryBlock::handleEvent +40 | L2 |
| 0x6e4930 | 152 | lButton::handleEvent | lToolButton::handleEvent, vtable | L2 |
| 0x6e49d0 | 287 | lButton::draw | vtable | L2 |
| 0x6e4af0 | 58 | lButton::enter | vtable | L2 |
| 0x6e4b30 | 26 | lCallback::operator_new | lButton::init | L2 |
| 0x6e4b50 | 26 | lCallback::operator_delete | lButton::destroy | L2 |
| 0x6e4b70 | 210 | MCSplashScreen::MCSplashScreen | Logistics::init | L5 |
| 0x6e4c80 | 203 | MCSplashScreen::~MCSplashScreen | ??_GMCSplashScreen@@UAEPAXI@Z | L5 |
| 0x6e4d90 | 4449 | MCSplashScreen::init | Logistics::init | L5 |
| 0x6e60a0 | 116 | MCSplashScreen::destroy | vtable | L5 |
| 0x6e6120 | 166 | MCSplashScreen::ShowGUIWindow | vtable | L5 |
| 0x6e61d0 | 139 | MCSplashScreen::showBlock | Logistics::init, CancelToConnect, CancelToLAN +5 | L5 |
| 0x6e6260 | 134 | LogPaintScrollTab | taken: lScrollTextObject::init | L2 |
| 0x6e62f0 | 323 | LogScrollTabEventHandler | taken: lScrollTextObject::init | L2 |
| 0x6e6440 | 422 | lScrollTextObject::init | GameList::init, vtable | L2 |
| 0x6e65f0 | 90 | lScrollTextObject::destroy | ??_GlScrollTextObject@@UAEPAXI@Z, ??_GGameList@@UAEPAXI@Z, vtable | L2 |
| 0x6e6650 | 562 | lScrollTextObject::draw | GameList::draw, vtable | L2 |
| 0x6e6990 | 137 | lScrollTextObject::display | vtable | L2 |
| 0x6e6a20 | 175 | lScrollTextObject::resize | vtable | L2 |
| 0x6e6ad0 | 131 | lScrollTextObject::ResetPortSize |  | L2 |
| 0x6e6b60 | 331 | lScrollTextObject::Print | vtable | L2 |
| 0x6e6cb0 | 193 | lScrollTextObject::PrintWrapped | vtable | L2 |
| 0x6e6d80 | 73 | lScrollTextObject::Clear | vtable | L2 |
| 0x6e6dd0 | 117 | lScrollTextObject::CalcFirstPixel |  | L2 |
| 0x6e6e50 | 275 | lScrollTextObject::PositionScrollTab | lScrollTextObject::init, lScrollTextObject::resize, lScrollTextObject::Print +1 | L2 |
| 0x6e6f70 | 284 | lScrollTextObject::ReceiveClick | vtable | L2 |
| 0x6e7090 | 128 | lScrollTextObject::getTextLine | WaitForCall, Dial, ModemListHandleEvent | L2 |
| 0x6e7110 | 70 | GameList::init | vtable | L2 |
| 0x6e7160 | 264 | GameList::draw | vtable | L2 |
| 0x6e7270 | 76 | IsSessionDeleted | GameList::handleEvent | L2 |
| 0x6e72c0 | 683 | GameList::handleEvent | vtable | L2 |
| 0x6e7570 | 83 | GameList::getSelectedGame | JoinGame, PlayerListHandleEvent, LanScreenHandleEvent | L2 |
| 0x6e75d0 | 144 | lSlider::lSlider | MCSplashScreen::init | L2 |
| 0x6e76a0 | 58 | lSlider::init | vtable | L2 |
| 0x6e76e0 | 63 | lSlider::destroy | ??_GlSlider@@UAEPAXI@Z, vtable | L2 |
| 0x6e7720 | 142 | lSlider::draw | vtable | L2 |
| 0x6e77b0 | 68 | lSlider::setCurrentValue | lSlider::handleEvent, ShowPreferences | L2 |
| 0x6e7800 | 262 | lSlider::handleEvent | vtable | L2 |

## `logistics/logmain.cpp`: 87 functions, 22.7 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x7007c0 | 16 | NewCampaignCDTester | taken: NewCampaign | M1 |
| 0x7007d0 | 16 | MCXCampaignCDTester | taken: NewMCXCampaign | M1 |
| 0x7007e0 | 16 | MPXCampaignCDTester | taken: ConnectScreen | M1b |
| 0x7007f0 | 16 | SaveCampaignCDTester | taken: SaveScreen | M1 |
| 0x700800 | 16 | LoadCampaignCDTester | taken: LoadScreen | M1 |
| 0x700810 | 16 | SoloCampaignCDTester | taken: SoloLoadScreen | M1 |
| 0x700820 | 16 | PrefCampaignCDTester | taken: ShowPreferences | M1 |
| 0x700830 | 16 | CineCampaignCDTester | taken: ReplayCinema | M1 |
| 0x700840 | 270 | CheckRegistryVersionNumber | NewCampaign, NewMCXCampaign, SaveScreen +5 | L10 |
| 0x700950 | 327 | WriteRegistryVersionNumber | NewCampaign, NewMCXCampaign, SaveScreen +5 | L10 |
| 0x700aa0 | 941 | NewCampaign | NewCampaignCDTester, taken: MCSplashScreen::init | M1 |
| 0x700e50 | 935 | NewMCXCampaign | MCXCampaignCDTester, taken: GenericScreen::init, MCSplashScreen::init | M1 |
| 0x701200 | 872 | SaveScreen | SaveCampaignCDTester, taken: GenericScreen::init, MCSplashScreen::init | L10 |
| 0x701570 | 1438 | ConnectScreen | MPXCampaignCDTester, taken: GenericScreen::init, MCSplashScreen::init | M1b |
| 0x701b10 | 866 | LoadScreen | LoadCampaignCDTester, taken: GenericScreen::init, MCSplashScreen::init | L10 |
| 0x701e80 | 876 | SoloLoadScreen | SoloCampaignCDTester, taken: MCSplashScreen::init | L10 |
| 0x7021f0 | 1139 | ShowPreferences | PrefCampaignCDTester, taken: GenericScreen::init, MCSplashScreen::init | M1 |
| 0x702670 | 124 | CancelPrefs | taken: MCSplashScreen::init | M1 |
| 0x7026f0 | 316 | WritePrefs | taken: MCSplashScreen::init | M1 |
| 0x702830 | 80 | ShowMultiPlayer |  | M1b |
| 0x702880 | 16 | ReplayCDTester |  | M1 |
| 0x702890 | 832 | ReplayCinema | CineCampaignCDTester, ReplayCDTester, taken: GenericScreen::init, MCSplashScreen::init | M1 |
| 0x702bd0 | 73 | ReturnToGame | taken: GenericScreen::init, MCSplashScreen::init | M1 |
| 0x702c20 | 35 | GameOverMan | taken: GenericScreen::init, MCSplashScreen::init +1 | M1 |
| 0x702c50 | 207 | LoadGame | taken: GenericScreen::init, MCSplashScreen::init +2 | L10 |
| 0x702d20 | 62 | LoadMPGame | taken: LoadMissionCallback | L10 |
| 0x702d60 | 110 | SaveWorkedCallback | taken: SaveGameCallback | L10 |
| 0x702dd0 | 376 | SaveGameCallback | ClearForSaveGameCallback, SaveGame | L10 |
| 0x702f50 | 111 | ClearForSaveGameCallback | taken: SaveGame | L10 |
| 0x702fc0 | 834 | SaveGame | LoadSaveScreenHandleEvent, taken: GenericScreen::init, MCSplashScreen::init | L10 |
| 0x703310 | 347 | DeleteCallbackTrue | taken: DeleteGame | L10 |
| 0x703470 | 70 | DeleteCallbackFalse | taken: DeleteGame | L10 |
| 0x7034c0 | 393 | DeleteGame | taken: GenericScreen::init, MCSplashScreen::init | L10 |
| 0x703650 | 50 | Cancel | lTextObject::handleEvent, GenericScreen::handleEvent, CancelBool +3, taken: GenericScreen::init, MCSplashScreen::init +4 | M1 |
| 0x703690 | 366 | CancelToConnect | taken: MCSplashScreen::init, JoinSerialSession | M1b |
| 0x703800 | 5 | CancelToMPlayer | taken: SessionScreen::init, SessionScreen::activate +1 | M1b |
| 0x703810 | 154 | CancelToLAN | taken: MCSplashScreen::init | M1b |
| 0x7038b0 | 158 | CancelToSession | taken: LoadMissionCallback | M1b |
| 0x703950 | 298 | ShowModemScreen | taken: MCSplashScreen::init | M1b |
| 0x703a80 | 171 | ShowSerialScreen | taken: MCSplashScreen::init | M1b |
| 0x703b30 | 136 | DoTheIPXThang | TCPIPXDialogCallback, CallDoTheIPXThang | M1b |
| 0x703bc0 | 141 | DoTheTCPThang | TCPIPXDialogCallback, CallDoTheTCPThang | M1b |
| 0x703c50 | 30 | TCPIPXDialogCallback | taken: ShowLANScreen | M1b |
| 0x703c70 | 5 | CallDoTheIPXThang | taken: ShowLANScreen | M1b |
| 0x703c80 | 5 | CallDoTheTCPThang | taken: ShowLANScreen | M1b |
| 0x703c90 | 989 | ShowLANScreen | taken: MCSplashScreen::init | M1b |
| 0x704070 | 1576 | DoExitToZone1 | taken: DoExitToZone | M1b |
| 0x7046a0 | 362 | DoExitToZone | taken: ShowInternet | M1b |
| 0x704810 | 264 | DoExitToMplayer | taken: ShowInternet | M1b |
| 0x704920 | 365 | ShowInternet | taken: MCSplashScreen::init | M1b |
| 0x704a90 | 187 | HostGame | taken: MCSplashScreen::init | M1b |
| 0x704b50 | 121 | ResetReadyRoom | JoinGame, CreateSession | M1b |
| 0x704bd0 | 500 | JoinGame | taken: MCSplashScreen::init | M1b |
| 0x704dd0 | 209 | CreateSession | taken: MCSplashScreen::init | M1b |
| 0x704eb0 | 241 | CreateSerialSession | taken: MCSplashScreen::init | M1b |
| 0x704fb0 | 142 | SerialJoinButtonPressed | taken: MCSplashScreen::init | M1b |
| 0x705040 | 456 | JoinSerialSession | SerialJoinButtonPressed, SerialScreenHandleEvent | M1b |
| 0x705210 | 247 | JoinModemSession | DialModemSession, ModemScreenHandleEvent | M1b |
| 0x705310 | 138 | DialModemSession | Dial, ModemScreenHandleEvent | M1b |
| 0x7053a0 | 203 | AllGoneCallback | taken: GOCallback | M1b |
| 0x705470 | 125 | GOCallback | GO | M1b |
| 0x7054f0 | 156 | GO | taken: MCSplashScreen::init | M1b |
| 0x705590 | 1 | Leave | taken: MCSplashScreen::init | M1b |
| 0x7055a0 | 378 | WaitForCall | taken: MCSplashScreen::init | M1b |
| 0x705720 | 52 | GetNumber | taken: MCSplashScreen::init | M1b |
| 0x705760 | 28 | CancelDial | taken: Dial | M1b |
| 0x705780 | 700 | Dial | taken: MCSplashScreen::init | M1b |
| 0x705a50 | 27 | ImageHandleEvent | taken: MCSplashScreen::init | M1b |
| 0x705a70 | 104 | ModemListHandleEvent | taken: Logistics::init | M1b |
| 0x705ae0 | 245 | PlayerListHandleEvent | ResetReadyRoom, taken: Logistics::init | M1b |
| 0x705be0 | 333 | ReadyRoomPlayerListHandleEvent | ResetReadyRoom, taken: Logistics::init | M1b |
| 0x705d30 | 160 | LanScreenHandleEvent | taken: Logistics::init | M1b |
| 0x705dd0 | 301 | LoadSaveScreenHandleEvent | taken: Logistics::init | L10 |
| 0x705f00 | 172 | ComPortTextHandleEvent | taken: Logistics::init | M1b |
| 0x705fb0 | 112 | SerialScreenHandleEvent | taken: Logistics::init | M1b |
| 0x706020 | 88 | ModemScreenHandleEvent | taken: Logistics::init | M1b |
| 0x706080 | 1 | PrefScreenHandleEvent | taken: Logistics::init | M1 |
| 0x706090 | 26 | SlideScreenBrightness | taken: MCSplashScreen::init | M1 |
| 0x7060b0 | 58 | SlideMusicVolume | taken: MCSplashScreen::init | M1 |
| 0x7060f0 | 50 | SlideRadioVolume | taken: MCSplashScreen::init | M1 |
| 0x706130 | 53 | SlideFXVolume | taken: MCSplashScreen::init | M1 |
| 0x706170 | 90 | EasyToggle | taken: MCSplashScreen::init | M1 |
| 0x7061d0 | 84 | RegularToggle | taken: MCSplashScreen::init | M1 |
| 0x706230 | 84 | HardToggle | taken: MCSplashScreen::init | M1 |
| 0x706290 | 59 | DoExit | LostPlayerHandler, taken: Logistics::handleLostPlayer, CheckExit | M1 |
| 0x7062d0 | 317 | CheckExit | BriefingScreen::handleEvent, PurchaseScreen::handleEvent, RepairScreen::handleEvent | M1 |
| 0x706410 | 165 | SaveUserName | HostGame, JoinGame, CreateSerialSession +3 | M1b |

## `logistics/logsession.cpp`: 54 functions, 19.0 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x70b6e0 | 106 | lToolButtonEventHandler | ChatTeamButtonEventHandler, taken: lToolButton::init | M3b |
| 0x70b750 | 37 | ChatTeamButtonEventHandler | taken: lChatInput::init | M3b |
| 0x70b780 | 71 | lScreenSwitchEventHandler | taken: SessionScreen::init | M3b |
| 0x70b7d0 | 73 | lToolButton::init | vtable | M3b |
| 0x70b820 | 93 | lToolButton::handleEvent | vtable | M3b |
| 0x70b880 | 380 | lToolButton::draw | vtable | M3b |
| 0x70ba00 | 307 | lSpinnerButton::handleEvent | vtable | M3b |
| 0x70bb40 | 100 | lSpinnerButton::draw | vtable | M3b |
| 0x70bbb0 | 353 | lChatInput::init | vtable | M3b |
| 0x70bd20 | 38 | lChatInput::destroy | ??_GlChatInput@@UAEPAXI@Z, vtable | M3b |
| 0x70bd50 | 289 | lChatInput::draw | vtable | M3b |
| 0x70be80 | 88 | lChatInput::display | vtable | M3b |
| 0x70bee0 | 575 | lChatInput::handleEvent | vtable | M3b |
| 0x70c160 | 258 | lChatInput::setCursorPos | lChatInput::handleEvent | M3b |
| 0x70c270 | 106 | PlayerNameObject::init | vtable | M3b |
| 0x70c2e0 | 49 | PlayerNameObject::destroy | ??_GPlayerNameObject@@UAEPAXI@Z, vtable | M3b |
| 0x70c320 | 98 | PlayerNameObject::draw | vtable | M3b |
| 0x70c390 | 338 | PlayerNameObject::handleEvent | vtable | M3b |
| 0x70c4f0 | 124 | PlayerNameObject::setPlayerName | PlayerNameObject::setPlayerId | M3b |
| 0x70c570 | 73 | PlayerNameObject::setPlayerId | SessionScreen::activate, SessionScreen::removePlayer | M3b |
| 0x70c5c0 | 16 | PlayerNameObject::setFont | PlayerNameObject::init | M3b |
| 0x70c5d0 | 32 | MPCancelCallback | taken: SessionScreen::fileReport, SessionScreen::loadMission | M3b |
| 0x70c5f0 | 309 | MPLoadWorkedCallback | taken: SessionScreen::loadMission | M3b |
| 0x70c730 | 158 | LoadMissionCallback | taken: SessionScreen::init | M3b |
| 0x70c7d0 | 301 | StartMissionCallback | taken: SessionScreen::init | M3b |
| 0x70c900 | 116 | techTabRoutine | taken: SessionScreen::controlsOn, SessionScreen::lockControls | M3b |
| 0x70c980 | 71 | incrementTeam1RP | taken: SessionScreen::controlsOn, SessionScreen::lockControls | M3b |
| 0x70c9d0 | 71 | incrementTeam2RP | taken: SessionScreen::controlsOn, SessionScreen::lockControls | M3b |
| 0x70ca20 | 75 | decrementTeam1RP | taken: SessionScreen::controlsOn, SessionScreen::lockControls | M3b |
| 0x70ca70 | 75 | decrementTeam2RP | taken: SessionScreen::controlsOn, SessionScreen::lockControls | M3b |
| 0x70cac0 | 112 | SessionScreenDrawRoutine | taken: SessionScreen::init | M3b |
| 0x70cb30 | 3507 | SessionScreen::init | vtable | M3 |
| 0x70d970 | 617 | SessionScreen::destroy | ??_GSessionScreen@@UAEPAXI@Z, vtable | M3 |
| 0x70dbe0 | 496 | SessionScreen::draw | vtable | M3 |
| 0x70ddd0 | 815 | SessionScreen::handleEvent | vtable | M3 |
| 0x70e100 | 29 | CompareLong | taken: SessionScreen::activate | M3b |
| 0x70e120 | 1356 | SessionScreen::activate | Logistics::setUpSessionScreen, GOCallback | M3 |
| 0x70e6b0 | 1421 | SessionScreen::assignPlayer | handleAppJoinTeam, SessionScreen::handleEvent, SessionScreen::activate | M3b |
| 0x70ec40 | 52 | SessionScreen::setTeam1RP | handleAppRPUpdate, incrementTeam1RP, decrementTeam1RP +2 | M3b |
| 0x70ec80 | 52 | SessionScreen::setTeam2RP | handleAppRPUpdate, incrementTeam2RP, decrementTeam2RP +2 | M3b |
| 0x70ecc0 | 459 | SessionScreen::setMap | SessionScreen::loadMission, SessionScreen::cancelMission | M3b |
| 0x70ee90 | 127 | SessionScreen::setMissionName | SessionScreen::loadMission, SessionScreen::cancelMission | M3b |
| 0x70ef10 | 127 | SessionScreen::setMapName | SessionScreen::loadMission, SessionScreen::cancelMission | M3b |
| 0x70ef90 | 165 | SessionScreen::someoneCheckedIn | MultiPlayerApplicationCallback, SessionScreen::activate, SessionScreen::removePlayer | M3b |
| 0x70f040 | 582 | SessionScreen::fileReport | handleAppFileReport, SessionScreen::removePlayer | M3b |
| 0x70f290 | 1947 | SessionScreen::loadMission | handleAppLoadMission, LoadMPGame | M3b |
| 0x70fa30 | 143 | SessionScreen::cancelMission | MPCancelCallback, SessionScreen::activate | M3b |
| 0x70fac0 | 171 | SessionScreen::fillDPIDArray | Logistics::initializeMultiplayer | M3b |
| 0x70fb70 | 150 | SessionScreen::checkGoodToGo | SessionScreen::assignPlayer, SessionScreen::fileReport, SessionScreen::removePlayer | M3b |
| 0x70fc10 | 680 | SessionScreen::removePlayer |  | M3b |
| 0x70fec0 | 366 | SessionScreen::setTeamTechBase | handleAppTechbaseChange, techTabRoutine, SessionScreen::lockControls | M3b |
| 0x710030 | 335 | SessionScreen::controlsOn | SessionScreen::activate, SessionScreen::someoneCheckedIn | M3b |
| 0x710180 | 305 | SessionScreen::controlsOff | SessionScreen::activate | M3b |
| 0x7102c0 | 688 | SessionScreen::lockControls | SessionScreen::loadMission | M3b |

## `logistics/logbri.cpp`: 20 functions, 19.0 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x6da4b0 | 1218 | BriefingScreen::init | Logistics::init | L12 |
| 0x6da9c0 | 3053 | BriefingScreen::drawBackground | Logistics::getCurrentMission | L12 |
| 0x6db5b0 | 279 | BriefingScreen::display | vtable | L12 |
| 0x6db6d0 | 1 | BriefingScreen::draw | vtable | L12 |
| 0x6db6e0 | 402 | BriefingScreen::destroy | ??_GBriefingScreen@@UAEPAXI@Z, vtable | L12 |
| 0x6db880 | 655 | BriefingScreen::mpCalcTonnages | BriefingScreen::calcTonnages, Logistics::HandleDeployForceMessage, Logistics::RemoveForceAtDropSlot | L12 |
| 0x6dbb10 | 974 | BriefingScreen::calcTonnages | MechBriefBlock::handleEvent, Logistics::setUpBriefingScreen, Logistics::processCheatCode | L12 |
| 0x6dbee0 | 899 | BriefingScreen::drawTonnageBar | BriefingScreen::mpCalcTonnages, BriefingScreen::calcTonnages, MechBriefBlock::handleEvent | L12 |
| 0x6dc270 | 3155 | BriefingScreen::handleEvent | vtable | L12 |
| 0x6dcef0 | 58 | BriefingScreen::ShowGUIWindow | vtable | L12 |
| 0x6dcf30 | 857 | BriefingScreen::setUpOperation | BriefingScreen::display, BriefingScreen::handleEvent, Logistics::setUpBriefingScreen | L12 |
| 0x6dd290 | 275 | BriefingScreen::setUpMission | BriefingScreen::drawBackground, BriefingScreen::handleEvent, Logistics::setUpBriefingScreen | L12 |
| 0x6dd3b0 | 81 | BriefingScreen::StopSmackerMovies | BriefingScreen::destroy, BriefingScreen::handleEvent, BriefingScreen::setUpOperation +4 | L12 |
| 0x6dd410 | 833 | BriefingScreen::setUpDeploy | MechBriefBlock::handleEvent, Logistics::setUpBriefingScreen | L12 |
| 0x6dd760 | 32 | MechBriefBlock::MechBriefBlock | BriefingScreen::setUpDeploy, Logistics::loadQuickStart, Logistics::HandleDeployForceMessage | L11 |
| 0x6dd7c0 | 75 | MechBriefBlock::init | BriefingScreen::setUpDeploy, Logistics::loadQuickStart, Logistics::HandleDeployForceMessage | L11 |
| 0x6dd810 | 75 | MechBriefBlock::init | BriefingScreen::setUpDeploy, Logistics::loadQuickStart, Logistics::HandleDeployForceMessage | L11 |
| 0x6dd860 | 19 | MechBriefBlock::destroy | ??_GMechBriefBlock@@UAEPAXI@Z, vtable | L11 |
| 0x6dd880 | 4841 | MechBriefBlock::handleEvent | vtable | L11 |
| 0x6deb90 | 1697 | MechBriefBlock::drawBackground | BriefingScreen::setUpDeploy, MechBriefBlock::init, MechBriefBlock::init +1 | L11 |

## `logistics/misslog.cpp`: 16 functions, 18.9 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x711140 | 146 | destroyAllFITFiles | aSystem::stop | L1 |
| 0x7111e0 | 2789 | MissionLogisticsBridge::missionResultsStartingFitWriter | Mission::EndScenario | L1 |
| 0x711cd0 | 1702 | MissionLogisticsBridge::missionResultsMechProfileWriter | MissionLogisticsBridge::missionResultsStartingFitWriter | L1 |
| 0x712380 | 1069 | MissionLogisticsBridge::missionResultsVehicleProfileWriter |  | L1 |
| 0x7127b0 | 885 | MissionLogisticsBridge::missionResultsWarriorProfileWriter | MissionLogisticsBridge::missionResultsStartingFitWriter | L1 |
| 0x712b30 | 4461 | MissionLogisticsBridge::logisticsStartingFitWriter | Logistics::prepareScenario | L9 |
| 0x713ca0 | 2079 | MissionLogisticsBridge::logisticsMechProfileWriter | LogMechList::saveMechText, Logistics::prepareMultiplayerScenario, MissionLogisticsBridge::logisticsStartingFitWriter +1 | L9 |
| 0x7144c0 | 1218 | MissionLogisticsBridge::logisticsVehicleProfileWriter | LogVehicleList::saveVehicleText, Logistics::prepareMultiplayerScenario, MissionLogisticsBridge::logisticsStartingFitWriter +1 | L9 |
| 0x714990 | 796 | MissionLogisticsBridge::logisticsWarriorProfileWriter | LogWarriorList::saveWarriorText, MissionLogisticsBridge::logisticsStartingFitWriter, MissionLogisticsBridge::logisticsSaveGame | L9 |
| 0x714cb0 | 5 | MissionLogisticsBridge::logisticsStartingFitReader |  | L9 |
| 0x714cc0 | 5 | MissionLogisticsBridge::logisticsMechProfileReader |  | L9 |
| 0x714cd0 | 5 | MissionLogisticsBridge::logisticsVehicleProfileReader |  | L9 |
| 0x714ce0 | 5 | MissionLogisticsBridge::logisticsWarriorProfileReader |  | L9 |
| 0x714cf0 | 4206 | MissionLogisticsBridge::logisticsSaveGame | Logistics::saveCampaign, Logistics::processCheatCode | L10 |
| 0x715d60 | 5 | MissionLogisticsBridge::logisticsLoadGame |  | L10 |
| 0x715d70 | 5 | MissionLogisticsBridge::missionToLogisticsBridgeSave |  | L10 |

## `logistics/logscrn.cpp`: 26 functions, 9.9 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x708e40 | 512 | LogInvScreen::createVehiclePane | Logistics::loadCampaign | L18 |
| 0x709040 | 1566 | LogInvScreen::createPurVehiclePane | Logistics::loadCampaign | L18 |
| 0x709660 | 228 | LogInvScreen::createMechInvBlock | MechSellCallback, MechInventoryBlock::handleEvent, Logistics::loadCampaign +2 | L18 |
| 0x709750 | 227 | LogInvScreen::createVhclInvBlock | VehicleSellCallback, VehicleInventoryBlock::handleEvent, Logistics::loadCampaign +2 | L18 |
| 0x709840 | 267 | LogInvScreen::createPilotInvBlock | PilotSellCallback, PilotInventoryBlock::handleEvent, Logistics::loadCampaign +3 | L18 |
| 0x709950 | 231 | LogInvScreen::drawBlankInvInfoBlock | MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent, VehicleInventoryBlock::handleEvent +5 | L18 |
| 0x709a50 | 207 | LogInvScreen::createCompInvBlock | MechSellCallback, CompSellCallback, CompInventoryBlock::handleEvent +5 | L18 |
| 0x709b20 | 699 | LogInvScreen::setUpMechInv | MechSellCallback, MechInventoryBlock::handleEvent, Logistics::setUpPurchaseScreen +6 | L18 |
| 0x709de0 | 378 | LogInvScreen::setUpMechPurchase | Logistics::setUpPurchaseScreen, PurchaseScreen::handleEvent, RepairScreen::handleEvent | L18 |
| 0x709f60 | 718 | LogInvScreen::setUpPilotInv | PilotSellCallback, PilotInventoryBlock::handleEvent, Logistics::setUpPurchaseScreen +8 | L18 |
| 0x70a230 | 705 | LogInvScreen::setUpCompInv | CompSellCallback, CompInventoryBlock::handleEvent, Logistics::setUpPurchaseScreen +10 | L18 |
| 0x70a500 | 691 | LogInvScreen::setUpVhclInv | VehicleSellCallback, VehicleInventoryBlock::handleEvent, Logistics::setUpPurchaseScreen +5 | L18 |
| 0x70a7c0 | 294 | LogInvScreen::setUpVehiclePurchase | Logistics::setUpPurchaseScreen, PurchaseScreen::handleEvent, RepairScreen::handleEvent | L18 |
| 0x70a8f0 | 301 | LogInvScreen::setUpPilotPurchase | Logistics::setUpPurchaseScreen, PurchaseScreen::handleEvent, RepairScreen::handleEvent +1 | L18 |
| 0x70aa20 | 118 | LogInvScreen::reIndexComponents | LogInvScreen::createPurVehiclePane, LogInvScreen::setUpCompPurchase | L18 |
| 0x70aaa0 | 288 | LogInvScreen::setUpCompPurchase | Logistics::setUpPurchaseScreen, PurchaseScreen::handleEvent, RepairScreen::handleEvent | L18 |
| 0x70abc0 | 783 | LogInvScreen::removePilot | PilotPurchaseCallback | L18 |
| 0x70aed0 | 660 | LogChatWindow::init | Logistics::init | L5 |
| 0x70b1b0 | 43 | LogChatWindow::~LogChatWindow | ??_GLogChatWindow@@UAEPAXI@Z | L5 |
| 0x70b1e0 | 13 | LogChatWindow::ShowGUIWindow | vtable | L5 |
| 0x70b1f0 | 115 | LogChatWindow::destroy | LogChatWindow::~LogChatWindow, vtable | L5 |
| 0x70b270 | 37 | LogChatWindow::handleNetworkMessage | Logistics::HandleChatMessage | L5 |
| 0x70b2a0 | 438 | LogChatWindow::processChatString | LogChatWindow::handleNetworkMessage, lChatInput::handleEvent | L5 |
| 0x70b460 | 47 | LogChatWindow::handleEvent | vtable | L5 |
| 0x70b490 | 425 | LogChatWindow::resize | Logistics::setUpBriefingScreen, SessionScreen::activate | L5 |
| 0x70b640 | 149 | LogChatWindow::reset | Logistics::setUpMainScreen | L5 |

## `logistics/logdlg.cpp`: 31 functions, 7.9 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x6df240 | 228 | LogDialogBox::init | Logistics::init | L3 |
| 0x6df330 | 159 | LogDialogBox::destroy | PurchaseDlg::destroy, ??_GPurchaseDlg@@UAEPAXI@Z, ??_GLogDialogBox@@UAEPAXI@Z, vtable | L3 |
| 0x6df3d0 | 863 | LogDialogBox::drawBackground | LogDialogBox::activate, PurchaseDlg::drawBackground | L3 |
| 0x6df730 | 16 | LogDialogBox::setTwoButton |  | L3 |
| 0x6df740 | 16 | LogDialogBox::setSpinner |  | L3 |
| 0x6df750 | 109 | LogDialogBox::activate |  | L3 |
| 0x6df7c0 | 53 | LogDialogBox::deactivate |  | L3 |
| 0x6df800 | 405 | PurchaseDlg::init | MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent, VehicleInventoryBlock::handleEvent +5 | L3 |
| 0x6df9a0 | 70 | PurchaseDlg::destroy | ??_GPurchaseDlg@@UAEPAXI@Z, vtable | L3 |
| 0x6df9f0 | 1235 | PurchaseDlg::handleEvent | vtable | L3 |
| 0x6dfef0 | 1050 | PurchaseDlg::drawBackground | PurchaseDlg::handleEvent | L3 |
| 0x6e0330 | 109 | PurchaseDlg::activate | MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent, VehicleInventoryBlock::handleEvent +5 | L3 |
| 0x6e03a0 | 74 | PurchaseDlg::deactivate | PurchaseDlg::handleEvent | L3 |
| 0x6e03f0 | 16 | PurchaseDlg::setCallback | MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent, VehicleInventoryBlock::handleEvent +5 | L3 |
| 0x6e0400 | 16 | LogDialogBox::setCallback |  | L3 |
| 0x6e0410 | 16 | LogDialogBox::setPort | MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent, VehicleInventoryBlock::handleEvent +5 | L3 |
| 0x6e0420 | 609 | ReusableDialog::init | RefitDialog::init, vtable | L3 |
| 0x6e0790 | 230 | ReusableDialog::destroy | ??_GReusableDialog@@UAEPAXI@Z, ??_GRefitDialog@@UAEPAXI@Z, vtable | L3 |
| 0x6e0880 | 486 | ReusableDialog::draw | vtable | L3 |
| 0x6e0a70 | 171 | ReusableDialog::handleEvent | vtable | L3 |
| 0x6e0b20 | 116 | ReusableDialog::activate | ShowConnectStatus, handleLocalPlayerRemoved, MultiPlayer::playerLeftGame +37 | L3 |
| 0x6e0ba0 | 167 | ReusableDialog::deactivate | DestroyConnectStatusWindow, ReusableDialog::handleEvent, lDialogButton::handleEvent +2 | L3 |
| 0x6e0c50 | 312 | ReusableDialog::setText | ShowConnectStatus, handleLocalPlayerRemoved, MultiPlayer::playerLeftGame +37 | L3 |
| 0x6e0d90 | 130 | ReusableDialog::setTwoButton | ShowConnectStatus, DestroyConnectStatusWindow, handleLocalPlayerRemoved +41 | L3 |
| 0x6e0e20 | 46 | lDialogButton::init | vtable | L3 |
| 0x6e0e50 | 214 | lDialogButton::draw | vtable | L3 |
| 0x6e0f30 | 146 | lDialogButton::handleEvent | vtable | L3 |
| 0x6e0fd0 | 297 | RefitDialog::setText | MechRepairBlock::handleEvent | L3 |
| 0x6e1100 | 495 | RefitDialog::draw | vtable | L3 |
| 0x6e12f0 | 214 | RefitDialog::wrapText | RefitDialog::draw | L3 |
| 0x6e13d0 | 42 | RefitDialog::init | vtable | L3 |

## `logistics/logrep.cpp`: 12 functions, 6.4 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x707410 | 459 | RepairScreen::init | Logistics::init | L22 |
| 0x7075e0 | 104 | RepairScreen::destroy | ??_GRepairScreen@@UAEPAXI@Z, vtable | L22 |
| 0x707650 | 182 | RepairScreen::selectMech | MechInventoryBlock::handleEvent, CompInventoryBlock::handleEvent, Logistics::setUpRepairScreen +1 | L22 |
| 0x707710 | 183 | RepairScreen::selectVehicle | VehicleInventoryBlock::handleEvent, Logistics::setUpRepairScreen, VehicleRepairBlock::handleEvent | L22 |
| 0x7077d0 | 502 | RepairScreen::addMechToList | MechInventoryBlock::handleEvent | L22 |
| 0x7079d0 | 785 | RepairScreen::addVehicleToList | VehicleInventoryBlock::handleEvent | L22 |
| 0x707cf0 | 739 | RepairScreen::removeMechFromList | MechRepairBlock::handleEvent | L22 |
| 0x707fe0 | 739 | RepairScreen::removeVehicleFromList | VehicleRepairBlock::handleEvent | L22 |
| 0x7082d0 | 205 | RepairScreen::drawBackground | Logistics::setUpRepairScreen | L22 |
| 0x7083a0 | 2217 | RepairScreen::handleEvent | vtable | L22 |
| 0x708c60 | 49 | RepairScreen::ShowGUIWindow | vtable | L22 |
| 0x708ca0 | 410 | RepairScreen::display | vtable | L22 |

## `logistics/logpur.cpp`: 5 functions, 3.8 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x7064c0 | 1002 | PurchaseScreen::init | Logistics::init | L25 |
| 0x7068b0 | 468 | PurchaseScreen::destroy | ??_GPurchaseScreen@@UAEPAXI@Z, vtable | L25 |
| 0x706a90 | 177 | PurchaseScreen::drawBackground | Logistics::setUpPurchaseScreen | L25 |
| 0x706b50 | 2155 | PurchaseScreen::handleEvent | vtable | L25 |
| 0x7073d0 | 49 | PurchaseScreen::ShowGUIWindow | vtable | L25 |

## `logistics/lport.cpp`: 16 functions, 2.9 KB, 16 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x710570 | 26 | lPort::operator_new | MechInventoryBlock::drawBackground, Logistics::drawMechBodyLoc, MechInventoryBlock::handleEvent +94 | ported |
| 0x710590 | 26 | lPort::operator_delete | MechInventoryBlock::destroy, MechInventoryBlock::deleteDiagram, Logistics::drawMechBodyLoc +100 | ported |
| 0x7105b0 | 281 | lPort::init | MechInventoryBlock::drawBackground, Logistics::drawMechBodyLoc, MechInventoryBlock::handleEvent +56 | ported |
| 0x7106d0 | 445 | lPort::init | MechInventoryBlock::handleEvent, PilotInventoryBlock::init, PilotInventoryBlock::handleEvent +59 | ported |
| 0x710890 | 119 | lPort::resize | vtable | ported |
| 0x710910 | 94 | lPort::destroy | MechInventoryBlock::destroy, MechInventoryBlock::deleteDiagram, Logistics::drawMechBodyLoc +101, vtable | ported |
| 0x710970 | 416 | lObject::init | InventoryBlock::init, MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent +39 | ported |
| 0x710b10 | 530 | lObject::destroy | ??_GCompInventoryBlock@@UAEPAXI@Z, ??_GlObject@@UAEPAXI@Z, ??_GInventoryBlock@@UAEPAXI@Z +63, vtable | ported |
| 0x710d30 | 7 | lObject::lport | MechInventoryBlock::init, MechInventoryBlock::handleEvent, PilotInventoryBlock::init +74 | ported |
| 0x710d40 | 26 | lObject::operator_new | MechSellCallback, MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent +33 | ported |
| 0x710d60 | 26 | lObject::operator_delete | ??_GCompInventoryBlock@@UAEPAXI@Z, ??_GlObject@@UAEPAXI@Z, ??_GInventoryBlock@@UAEPAXI@Z +35 | ported |
| 0x710d80 | 160 | lObject::draw | lDialogButton::draw, lButton::draw, lToolButton::draw +3, vtable | ported |
| 0x710e20 | 439 | lObject::display | BriefingScreen::display, lTextObject::display, RepairScreen::display +1, vtable | ported |
| 0x710fe0 | 85 | lObject::resize | LogChatWindow::resize, vtable | ported |
| 0x711040 | 89 | lObject::FillBox | PlayerNameObject::draw, SessionScreenDrawRoutine | ported |
| 0x7110a0 | 154 | lObject::setBackground | vtable | ported |

## `logistics/smuti.cpp`: 3 functions, 1.6 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x728e10 | 186 | SMUTI::init | Logistics::getCurrentMission | L5 |
| 0x728ed0 | 1223 | SMUTI::process | aChatWindow::processChatString, MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent +10 | L5 |
| 0x729430 | 237 | SMUTI::checkWrap | SMUTI::process | L5 |

## `logistics/ticker.cpp`: 10 functions, 1.4 KB, 10 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x729520 | 70 | Ticker::init | Logistics::init | ported |
| 0x729570 | 64 | Ticker::init | Logistics::init | ported |
| 0x7295b0 | 171 | Ticker::destroy | Ticker::~Ticker, vtable | ported |
| 0x729660 | 346 | Ticker::handleEvent | vtable | ported |
| 0x7297c0 | 16 | Ticker::setFont | Logistics::init | ported |
| 0x7297d0 | 426 | Ticker::setString | MechInventoryBlock::handleEvent, PilotInventoryBlock::handleEvent, VehicleInventoryBlock::handleEvent +12 | ported |
| 0x729980 | 25 | Ticker::setPos | Logistics::setUpPurchaseScreen, Logistics::setUpBriefingScreen, Logistics::setUpRepairScreen +2 | ported |
| 0x7299a0 | 141 | Ticker::setMaxWidth | Ticker::init | ported |
| 0x729a30 | 16 | Ticker::setPort | Logistics::setUpPurchaseScreen, Logistics::setUpBriefingScreen, Logistics::setUpRepairScreen +1 | ported |
| 0x729a40 | 154 | Ticker::setBackPane | Logistics::init | ported |

## `logistics/loggen.h`: 6 functions, 0.1 KB, 0 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x6e0690 | 26 | lButton::leave | vtable | L2 |
| 0x6e06b0 | 7 | lButton::getUpPicture | vtable | L2 |
| 0x6e06c0 | 7 | lButton::getOverPicture | vtable | L2 |
| 0x6e06d0 | 7 | lButton::getDownPicture | vtable | L2 |
| 0x6e06e0 | 7 | lButton::getGrayPicture | vtable | L2 |
| 0x6e06f0 | 7 | lButton::callback | vtable | L2 |

## `logistics/ticker.h`: 2 functions, 0.0 KB, 2 ported

| Address | Bytes | Function | Callers | Story |
|---|---|---|---|---|
| 0x6f03d0 | 1 | Ticker::draw | vtable | ported |
| 0x6f03e0 | 1 | Ticker::display | vtable | ported |
