# Auftrag TF1: Die 39 roten Tests

Erster vollständiger Testlauf am 2. Januar 2027, `jam/spiel` 24dcb29 mit Unreal 5.8 auf dem Mac, ohne importierte Modelle: **168 Tests, 129 grün, 39 rot, kein Absturz.** Den Lauf hat Main ausgewertet.

## Regeln

- Kein Test wird gelockert. Zuerst die Ursache bestimmen: Fehler im Spiel, Fehler im Testaufbau, fehlende Modelle, oder nur 5.8 und Mac.
- Ist der Testaufbau falsch, den Aufbau korrigieren, nicht die Erwartung.
- Je Ursache ein Commit auf `jam/probebau`. Viele Tests teilen sich vermutlich dieselbe Ursache, deshalb nach Gruppen vorgehen und nach jeder Gruppe nur die betroffenen Tests neu laufen lassen.
- Schießgefühl 7f5a804 bleibt unberührt. Scheint ein Test dagegen zu sprechen, melden.
- Hauptweg, Koop, Nebenquests und Drohnen werden gerade auf eigenen Zweigen geändert. Korrekturen klein und örtlich halten.

## Gruppen, schwerste zuerst

Die Ursachen sind Vermutungen von Main aus den Meldungen, nicht geprüft.

1. **Schüsse kommen im Test nicht an:** vier Tests unter `Weapons` und `CharacterAnim`. Die Munition bleibt unverändert. Entweder schießt die Figur in der Testwelt nicht, oder der Waffenwechsel verwirft ehrliche Schüsse. Zuerst klären, es geht um das Herz des Spiels.
2. **Spieler nimmt keinen Schaden:** Boss-Neustart, Leiter, Rettung. Möglich ist der Schutz nach dem Erscheinen oder eine Testwelt, die nicht richtig gestartet ist.
3. **Patience mit Magazin 0 nach dem Laden** und nicht ausgerüstet nach H7.
4. **Speichern und Laden an jeder Stelle** bricht beim Ostgeschütz ab, dazu `a2_welded` und die Uhr.
5. **Laufwege:** In der Galerie kommen nur 5 von 10 Läufern an, im Wurzelschacht 8, im Hof 9, mit über 30 Sekunden Stillstand. Das kann ein echter Fehler im Spiel sein.
6. **Trefferzonen wiederverwendeter Gegner** bleiben aus: Körperteile hätten nach dem zweiten Erscheinen keine Kollision.
7. **Strenges Lesen der Daten:** Felder wie `MoveSpeedScale` und `DropFps` fehlen in den Dateien. Werte ergänzen oder als freiwillig kennzeichnen.
8. **Trucks:** Die Testdatei wird unter einem falschen Pfad gesucht.
9. Der Rest einzeln.

## Liste

| Test | Erste Meldung |
| --- | --- |
| `Outpost.AI.GroupCapFlankingAndStealth` | Ensure condition failed: false  [File:./Runtime/Core/Private/HAL/ConsoleManager.cpp] [Line: 4916]  |
| `Outpost.AI.NavMeshPathsInGraybox` | Expected 'Hof: all 10 active runners reached the player' to be 10, but it was 9. |
| `Outpost.AmbientDrones.SkyCatalogHimmelJsonTowlineAndOffsets` | Expected 'Towline outbound mesh is Towline/SM_TW_Sky.fbx' to be "Towline/SM_TW_Sky.fbx", but it was "". |
| `Outpost.Boss.BroodReleaseEventResetReloadAndLateJoin` | Expected 'Fall completes to impact and Quest H8 finishes even if player died after release (Finding 1)' to be true. |
| `Outpost.Boss.DataJsonStrict` | LogJson: JsonObjectToUStruct - Missing JSON value named DropFps |
| `Outpost.Boss.I6bDownedRestartAndDroneIgnore` | Expected 'Mid-fight state dirty before player goes down' to be true. |
| `Outpost.Boss.NoDuplicateDuringCeilingFallAndVictoryLock` | Expected 'Player downed mid-fall' to be false. |
| `Outpost.Boss.PorterResetOnPlayerDeath` | Expected 'Real player died via TakeDamage' to be false. |
| `Outpost.CharacterAnim.WeaponSwapNoDoubleShot150msLag` | Expected 'Honest early shot under 150 ms + jitter was genuinely buffered (not dropped)' to be true. |
| `Outpost.Data.WeaponsAndEnemiesJson` | LogJson: JsonObjectToUStruct - Missing JSON value named MoveSpeedScale |
| `Outpost.DeathUi.PhasesDelegatesAndBossRules` | World teardown clears active DeathScreen: The two values are not equal. |
| `Outpost.Hud.RulesAmmoGhost` | Expected 'Next unseen hint (Aim) shows after cooldown' to be true. |
| `Outpost.Inventory.TwoPlayersPersistenceReplicationAndSafety` | Expected 'Exactly one UI change broadcast after full bunch sync' to be 1, but it was 2. |
| `Outpost.JamRules.AllTextFilesCleanLocalizationAndNoDemo` | Expected 'Valid JSON syntax: A1.json' to be true. |
| `Outpost.Ladder.JumpOffCombatBlockAndEnemyKnockOff` | Expected 'TakeDamage applied damage' to be true. |
| `Outpost.Ladder.RealWorldTicksClimbUpAndDownViaInput` | Ensure condition failed: false  [File:./Runtime/CoreUObject/Private/UObject/UObjectGlobals.cpp] [Line: 3321]  |
| `Outpost.Lift.RealWorldRideShaftRecoveryEvictAndPerPlayer` | Expected 'Rider rode upward with moving cabin (StartZ=-2506 MidRiderZ=-2232 MidCabinZ=-764)' to be true. |
| `Outpost.Map.GrayboxFloorTransitions` | Expected 'Mouse cursor shown while world map open' to be true. |
| `Outpost.Menu.SoloMainMenuHaltsSimulationAndDefersLoad` | Expected 'Finding 1: Standalone world is paused while in Main Menu' to be true. |
| `Outpost.Model.EveryBoneHitZoneAndBreakRestoreOnReuse` | Expected 'Reused enemy restores part 2 collision' to be true. |
| `Outpost.Model.FallbackWhenAssetsMissing` | Expected 'Optional Shepherd capsule point light is lit while capsule intact' to be true. |
| `Outpost.Quest.CoopIdentityWaveAndPersonalDialog` | Expected 'DialogOwner summary carries personal quest line H1-05' to be true. |
| `Outpost.Quest.EndingFallbackOnlyAfterTwoFailedRecoveries` | Expected 'Case 1: recovery 1/2 logged warning' to be true. |
| `Outpost.Quest.K1CoreEventsSupplyCratesAndClock` | Expected 'Install clock spring at ground fallbackCm' to be true. |
| `Outpost.Quest.K1PropsA2WeldedEggsAndOverflight` | Expected 'Exported save persists a2_welded' to be true. |
| `Outpost.Quest.Review28441c8ImportAndReset` | Expected 'SwitchOverrides cleared after ResetAllProgress' to be true. |
| `Outpost.Quest.ReviewRound3SoloMenuWeaponsFlagsAndSpawns` | Expected 'H7 shrine granted AND equipped patience' to be true. |
| `Outpost.Quest.SaveAndFreshReloadEveryStep` | Expected 'Cycle 10: objective 'h2b_east_gun.h2b_gun_defend' completed cleanly after cold reload' to be false. |
| `Outpost.Rescue.UnreachableFallbackAllyReviveBossWipeAndSave` | Expected 'Embedded body spot is NOT directly reachable' to be false. |
| `Outpost.Save.PatienceAmmoPreservedAfterDeferredMenuLoad` | Expected 'Full 75/600: Patience magazine preserved exactly' to be 75, but it was 0. |
| `Outpost.Save.QuitInMainMenuPreservesSaveAndNewGameSaves` | Expected 'Cycle 1: backup save bytes untouched' to be true. |
| `Outpost.Traffic.ConfigZufahrtOutlookVehicleAndRules` | Expected 'traffic.json with Zufahrt.json and core.json loads cleanly' to be true. |
| `Outpost.Traffic.ObstacleStopHornReverseGateCombatAndMissingFiles` | Expected 'Load traffic fixture for obstacle test' to be true. |
| `Outpost.Traffic.SweptVolumeLateralOverlapNoDisplaceAndSpawnSafety` | Expected 'Load fixture config for swept-volume unit checks' to be true. |
| `Outpost.Traffic.TwoClientsSyncLateJoinAndPhaseGate` | Expected 'Server loads complete traffic fixture' to be true. |
| `Outpost.Weapons.BufferedSwapBackdateRateBoundWithHitches` | Expected 'World service_pistol: early shot buffered' to be true. |
| `Outpost.Weapons.PatienceSlotMovementSoulAndH2bRepairBonus` | Expected 'Patience slows walk speed vs Carbine' to be true. |
| `Outpost.Weapons.RealWorldTicksFullMagAndReloadViaInput` | Expected '7f5a804 Hand at mid-aim FOV (80 deg) == (41, 10, -17.5)' to be true. |
| `Outpost.Weapons.SwapCreditResetNoLostOrDoubleShots` | Expected 'World: Pistol shot accepted' to be 11, but it was 12. |
