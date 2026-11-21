# Monitoring Dashboard App Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add a Monitoring dashboard app, on the player's workstation only. It shows server cards with status, an error-rate sparkline and four metrics, plus an alert banner, an event log and a desktop badge. It is driven by investigation tags through an always-on simulation.

**Architecture:**
- `DT_ServerStates` rows describe one server in one state.
- A pure resolver (`MonitoringStates`) picks each server's active row from the reached tags.
- `UMonitoringSubsystem` (GameInstance subsystem, tickable) owns transitions, noise, the 1 Hz history, the alert queue and the displayed-status timing. It runs whether or not the app is open.
- `UMonitoringApplication` is a thin view.
- `UMonitoringLibrary` formats values and colors for Blueprint, and `UMonitoringSparkline` draws the history.
- The UI is `WBP_MonitoringApp` + `WBP_ServerCard`.

**Tech Stack:** Unreal Engine 5.8 C++ (module `arch_of_a_dead_ser`), UMG/Slate (`OnPaint` + `FSlateDrawElement::MakeLines`), GameplayTags, `FTickableGameObject`, UE Automation tests. Asset work goes through unreal-mcp.

**Spec:** `docs/superpowers/specs/2026-11-20-monitoring-app-design.md`

## Global Constraints

- Module `arch_of_a_dead_ser`, API macro `ARCH_OF_A_DEAD_SER_API`, keep the Public/Private split. Tests go in `Source/arch_of_a_dead_ser/Private/Tests/` with `#if WITH_DEV_AUTOMATION_TESTS`, flags `EditorContext | EngineFilter`, and names `ArchDeadServer.Monitoring.*`.
- No server names, tag names or thresholds hard-coded outside test data and `DT_ServerStates`.
- New tags in `Config/DefaultGameplayTags.ini`:
  - `Computer.Player` (DevComment "Player's workstation, MainOffice");
  - `Incident.Debug.Dashboard.Degrade`, `.Outage`, `.Recover`, `.NewServer`;
  - `Incident.Test.Monitoring.A`, `.B` (automation tests only).
- Simulation constants: 1 sample per second; history 600 samples; alert list cap 50; transition ease = smoothstep `t*t*(3-2t)`; row defaults `TransitionSeconds=30`, `NoisePercent=3`, `AlertDelaySeconds=0`.
- In-world clock for alerts: 14:00 plus elapsed simulation seconds, formatted `HH:MM`.
- Paths:
  - `/Game/Features/Computers/DT_ServerStates`
  - `/Game/Features/Computers/Apps/BP_MonitoringApp`
  - `/Game/Features/Computers/Apps/DA_App_Monitoring`
  - `/Game/Ui/Computer/Apps/WBP_MonitoringApp`
  - `/Game/Ui/Computer/Apps/WBP_ServerCard`
- `DA_App_Monitoring`: `AppId=Monitoring`, `DisplayName="Monitoring"`, size 900×620. Install it **only** on the placed `BP_ComputerScreen` instance whose `ComputerId == Computer.Player` (in `/Game/Maps/MainOffice`), listed after Mail and Wiki. **Not** on the class default.
- Palette as in the Mail and Wiki plans:
  - background `(0.006,0.012,0.022)`, panel `(0.016,0.027,0.042)`;
  - accent `(0.04,0.42,0.36)`, teal `(0.10,0.75,0.65)`;
  - text `(0.80,0.86,0.90)`, muted `(0.42,0.50,0.56)`, warn `(0.85,0.30,0.20)`.
- Status colors:
  - Healthy `(0.24,0.81,0.56)`
  - Degraded `(0.94,0.71,0.24)`
  - Down = warn
  - Unreachable = muted
- Read the memory note `unreal-mcp-graph-dsl-quirks` before any Blueprint work. Save only named asset paths (never save-all: it re-saves `BP_WoodDoor`). Never stage `Content/World/Components/BP_WoodDoor.uasset` or `Content/Input/IMC_MouseLook.uasset`.
- Branch `monitoring-app` from `wiki-app`.

### Build and test commands

The editor must be **closed** for C++ builds. Quit with `osascript -e 'tell application "UnrealEditor" to quit'`. Relaunch with:

```bash
open -a "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app" --args "$PWD/arch_of_a_dead_ser.uproject" -ExecCmds="ModelContextProtocol.StartServer"
```

**Build:**

```bash
"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" arch_of_a_dead_serEditor Mac Development -Project="$PWD/arch_of_a_dead_ser.uproject" -WaitMutex
```

Expected: `Result: Succeeded`.

**Test:**

```bash
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/arch_of_a_dead_ser.uproject" -ExecCmds="Automation RunTests ArchDeadServer;Quit" -unattended -nullrhi -nopause -nosplash -log -testexit="Automation Test Queue Empty"
grep "Test Completed. Result=" "$(ls -t "$HOME/Library/Logs/Unreal Engine/arch_of_a_dead_serEditor/"arch_of_a_dead_ser*.log | head -1)"
```

Expected: every line is `Result={Success}`. There are 36 existing tests plus this plan's new ones.

## Review Focus

1. **Two states land before the first one's alert fires** (for example Degrade, then Outage 2 s later). The Degrade alert and its amber status still happen at their time, then the Outage rule applies. Test: `ArchDeadServer.Monitoring.StatusQueuedAcrossStates` (Task 3).
2. **Noise near the limits:** uptime 99.98% with noise must never display above 100%, and response never below 0. Test: `ArchDeadServer.Monitoring.NoiseClampsValues` (Task 2).
3. **Missing or empty table:** no servers, no crash, one warning. Test: `ArchDeadServer.Monitoring.NullTableNoServers` (Task 2).
4. **Leaving Unreachable** drifts from the last real values, not from zero. Test: `ArchDeadServer.Monitoring.LeaveUnreachableFromLastValues` (Task 2).
5. **Sparkline with all-NaN or one-sample history** draws nothing or a single point, never divides by zero. Test: `ArchDeadServer.Monitoring.SparklineDegenerateHistory` (Task 4).

---

### Task 1: Server state data and resolver

**Files:**
- Create: `Public/MonitoringTypes.h`, `Public/MonitoringStates.h`, `Private/MonitoringStates.cpp`
- Test: `Private/Tests/MonitoringTestData.h`, `Private/Tests/MonitoringStatesTests.cpp`
- Modify: `Config/DefaultGameplayTags.ini` (all tags in Global Constraints)

**Interfaces:**
- Produces (in `MonitoringTypes.h`):
  - `UENUM(BlueprintType) enum class EServerStatus : uint8 { Healthy, Degraded, Down, Unreachable };`
  - `UENUM(BlueprintType) enum class EMonitoringAlertSeverity : uint8 { Info, Warning, Critical };`
  - `UENUM(BlueprintType) enum class EServerMetric : uint8 { Uptime, ErrorRate, ResponseTime, Health };`
  - `USTRUCT(BlueprintType) FServerStateRow : FTableRowBase`, with the fields of spec §7.1 in order:
    - `ServerId`, `DisplayName`, `CardOrder`;
    - `ActivationTag` (`Categories="Incident"`), `StateOrder`, `Status`;
    - `UptimePercent`, `ErrorRatePercent`, `ResponseTimeMs`, `bResponseTimeout`, `HealthScore`;
    - `TransitionSeconds=30`, `NoisePercent=3`;
    - `AlertText`, `AlertSeverity=Warning`, `AlertDelaySeconds=0`.
    - Plus `float GetTarget(EServerMetric) const`.
  - `USTRUCT(BlueprintType) FServerStateSelection { FName ServerId; FName RowName; FServerStateRow Row; int32 CardOrder; }`
- Produces (in `MonitoringStates.h`): `namespace MonitoringStates { ARCH_OF_A_DEAD_SER_API TArray<FServerStateSelection> ResolveActiveStates(const UDataTable* Table, const FGameplayTagContainer& ReachedTags); }`
  - A row is eligible when its `ActivationTag` is empty or reached.
  - Per server, the highest `StateOrder` wins. On a tie, the lower row name wins, with one `LogTemp` warning per pair per call.
  - A server with no eligible row is omitted.
  - `CardOrder` comes from the starting row (empty tag) if any, otherwise from the lowest-StateOrder row.
  - Results are sorted by CardOrder, then ServerId.
  - A null table returns an empty array with one warning.
- `MonitoringTestData.h`:
  - `AddState(UDataTable*, FName Row, FName Server, int32 CardOrder, const TCHAR* Tag /*nullable*/, int32 StateOrder, EServerStatus, float Uptime, float Err, float RespMs, float Health)` defaults to `TransitionSeconds=10`, `NoisePercent=0`, no alert, and returns `FServerStateRow*` for tweaks.
  - `MakeTestTable()` builds:
    - `web` (order 1): `Web_Start` Healthy (99.9, 0.5, 80, 95).
    - `db` (order 2):
      - `Db_Start` Healthy (99.9, 1, 100, 90);
      - `Db_Bad`, tag `Incident.Test.Monitoring.A`, order 10, Degraded (99, 20, 2000, 40);
      - `Db_Gone`, tag `.B`, order 20, Unreachable.
    - `late` (order 0): only `Late_On`, tag `.B`, order 1, Healthy (100, 0, 50, 99).

- [ ] **Step 1:** Create branch `monitoring-app` from `wiki-app`; add the ini tags.
- [ ] **Step 2: Write the failing tests:**
  - `ArchDeadServer.Monitoring.ResolveStartStates`: no tags → `[web, db]` with rows `Web_Start`, `Db_Start`; `late` absent.
  - `ArchDeadServer.Monitoring.ResolveHighestOrderWins`: tags A+B → db row `Db_Gone`; with A only → `Db_Bad`.
  - `ArchDeadServer.Monitoring.ResolveGatedServerAppears`: tag B → order `[late, web, db]`, since late's CardOrder 0 comes from its only row.
  - `ArchDeadServer.Monitoring.ResolveTieLowerRowName`: add `Db_Alt` with tag A and order 10 → with A, the db row is `Db_Alt` (`"Db_Alt" < "Db_Bad"`), and `AddExpectedError` covers the warning.
- [ ] **Step 3:** Build → expected compile failure (`MonitoringTypes.h` not found).
- [ ] **Step 4: Implement** the types and `ResolveActiveStates`.
- [ ] **Step 5:** Build + test → `Monitoring.Resolve*` pass; the full suite is green.
- [ ] **Step 6: Commit** `feat: add monitoring server state rows and resolver`.

---

### Task 2: Monitoring subsystem simulation (values, history, transitions)

**Files:**
- Create: `Public/MonitoringSubsystem.h`, `Private/MonitoringSubsystem.cpp`
- Test: `Private/Tests/MonitoringSubsystemTests.cpp`

**Interfaces:**
- Consumes: Task 1 `ResolveActiveStates`, `FServerStateRow`; `UInvestigationStateSubsystem::OnTagAddedNative`, `GetTags()`.
- Produces:
  - `USTRUCT(BlueprintType) FServerSnapshot`:
    - `FName ServerId; FText DisplayName;`
    - `EServerStatus Status /*displayed, Task 3*/; EServerStatus TargetStatus;`
    - `float Uptime, ErrorRate, ResponseTimeMs, Health;`
    - `bool bHasData; bool bResponseTimeout;`
  - `UCLASS() UMonitoringSubsystem : public UGameInstanceSubsystem, public FTickableGameObject`:
    - `static UMonitoringSubsystem* Get(const UObject* WorldContextObject);`
    - `UFUNCTION(BlueprintPure) TArray<FServerSnapshot> GetServers() const;` in resolver order.
    - `UFUNCTION(BlueprintPure) TArray<float> GetHistory(FName ServerId, EServerMetric Metric) const;` oldest first; NaN = no data.
    - `UPROPERTY(Config) TSoftObjectPtr<UDataTable> ServerStatesTable;` default `/Game/Features/Computers/DT_ServerStates.DT_ServerStates`.
    - Delegates, dynamic + native, same convention as Mail:
      - `OnServersChanged` / `OnServersChangedNative` (no params);
      - `OnSampled` / `OnSampledNative` (no params).
    - Test seams: `void InitializeForTest(UDataTable* Table, UInvestigationStateSubsystem* State);` and `void AdvanceForTest(float Seconds);`. The latter steps the simulation in 0.1 s increments.
    - Tickable: `IsTickable()` is false in test mode and before init. It doesn't tick when paused (the `FTickableGameObject` default). `GetStatId` uses `RETURN_QUICK_DECLARE_CYCLE_STAT`.
- Behavior (spec §7.3, §7.4):
  - **Init:** each resolved server is settled on its targets, and its history is pre-filled with 600 noisy samples.
  - **Tag:** re-resolve.
    - Changed row → transition from the current base values, or from the last real values when coming from Unreachable.
    - New server → empty history; it drifts from 0 and shows `bHasData=false` until past half the transition.
    - Broadcast `OnServersChanged`.
  - **Each step:** advance the eased base and set current = base + the held noise (so values move smoothly between samples).
  - **Each whole second:** redraw the held noise (uniform ±`NoisePercent`% of each target). Clamp uptime, error rate and health to [0, 100] and response to ≥0. Append one sample per metric (NaN while `!bHasData`), cap at 600, and broadcast `OnSampled`.
  - **Unreachable:** `bHasData=false`, and the base is frozen at the last real values.
  - `bResponseTimeout` in the snapshot is true only when the row flag is set **and** the transition has finished.
  - Noise: an `FRandomStream` per server, seeded with `GetTypeHash(ServerId)`.

- [ ] **Step 1: Write the failing tests** (Task 1 table; state from `NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>())`; tolerance 0.01):
  - `ArchDeadServer.Monitoring.SettledAtStart`: db ErrorRate == 1, `GetHistory(db, ErrorRate).Num() == 600`, all samples == 1.
  - `ArchDeadServer.Monitoring.TransitionEasesToTarget`:
    - AddTag A, `AdvanceForTest(5)` → db ErrorRate is strictly between 1 and 20, equal to `1 + 19*smoothstep(0.5)` ±0.5;
    - `AdvanceForTest(6)` → exactly 20;
    - history is still capped at 600.
  - `ArchDeadServer.Monitoring.RetargetMidDriftFromCurrent`: add row `Db_Worse` (tag `Incident.Debug.Dashboard.Degrade`, order 15, Degraded, err 50) → AddTag A, advance 5, record the db ErrorRate V; AddTag Degrade, advance 0.1 → the value is within 1 of V (not 1, 20 or 50); advance 10.1 → 50.
  - `ArchDeadServer.Monitoring.UnreachableNoData`: AddTag B → db `bHasData` false; after 3 s, the last 3 ErrorRate samples are NaN.
  - `ArchDeadServer.Monitoring.LeaveUnreachableFromLastValues`: add `Db_Back` (tag `Incident.Debug.Dashboard.Recover`, order 30, Healthy err 1) → A, advance 11 (err 20), B, advance 2, Recover, advance 0.1 → err within 0.5 of 20.
  - `ArchDeadServer.Monitoring.NewServerComesOnline`: AddTag B → `late` appears, history `Num()==0`, `bHasData` false; after 4 s still false and samples NaN; after 11 s `bHasData` true and Uptime == 100.
  - `ArchDeadServer.Monitoring.NoiseClampsValues`: a row with uptime 99.98, noise 50% → over 100 samples, every Uptime sample is ≤100 and every ResponseTime sample is ≥0.
  - `ArchDeadServer.Monitoring.NullTableNoServers`: `InitializeForTest(nullptr, State)` → `GetServers()` is empty, and `AdvanceForTest(2)` doesn't crash (`AddExpectedError` for the warning).
  - `ArchDeadServer.Monitoring.InstantTransition`: a row with `TransitionSeconds=0` → AddTag, advance 0.1 → exact target.
- [ ] **Step 2:** Build → expected compile failure.
- [ ] **Step 3: Implement** the subsystem per the behavior above. `Initialize(FSubsystemCollectionBase&)` uses `Collection.InitializeDependency<UInvestigationStateSubsystem>()` and loads the table synchronously.
- [ ] **Step 4:** Build + test → all `Monitoring.*` tests pass; the full suite is green.
- [ ] **Step 5: Commit** `feat: add always-on monitoring simulation subsystem`.

---

### Task 3: Alerts, displayed status and the debug console command

**Files:**
- Modify: `Public/MonitoringSubsystem.h`, `Private/MonitoringSubsystem.cpp`, `Public/MonitoringTypes.h`
- Test: `Private/Tests/MonitoringAlertTests.cpp`

**Interfaces:**
- Consumes: Task 2 subsystem.
- Produces:
  - `USTRUCT(BlueprintType) FMonitoringAlert { FName ServerId; FText Text; EMonitoringAlertSeverity Severity; float SimTime; FText ClockText /*"HH:MM"*/; }`
  - On `UMonitoringSubsystem`:
    - `UFUNCTION(BlueprintPure) TArray<FMonitoringAlert> GetAlerts() const;` newest first, cap 50.
    - `UFUNCTION(BlueprintPure) int32 GetUnacknowledgedAlertCount() const;` counts Warning + Critical only.
    - `UFUNCTION(BlueprintCallable) void AcknowledgeAlerts();`
  - Delegates:
    - `OnAlert(FMonitoringAlert)` / `OnAlertNative`;
    - `OnAlertCountChanged` / `OnAlertCountChangedNative` (no params), fired when an alert is added and on acknowledge.
  - Console `Monitoring.Dump`: logs one line per server: id, displayed/target status, values, bHasData.
- Behavior (spec §7.3 displayed-status timing):
  - On a row change, enqueue one pending event `{FireTime, ServerId, Status=Row.Status, optional alert}`.
    - FireTime = now + `AlertDelaySeconds` when `AlertText` is non-empty.
    - Otherwise FireTime = now + `TransitionSeconds/2` (now when 0).
  - So a newer state's switch never overtakes a pending one, an event's FireTime is `max(own FireTime, latest pending FireTime for that server)`.
  - Pending events are never cancelled. They fire in FireTime order, ties in enqueue order. Firing sets the displayed status and, if there is an alert, records it and broadcasts.
  - Servers at init start with displayed status = target status and no events.
  - A new server starts at displayed status Unreachable until its event fires.
  - Clock text: `14:00` + `floor(SimTime)` seconds, formatted `HH:MM`.

- [ ] **Step 1: Write the failing tests** (Task 1 table; set an alert on `Db_Bad` with "db errors", Warning, delay 3; `Db_Gone` with "db gone", Critical, delay 0):
  - `ArchDeadServer.Monitoring.StatusSwitchesWithAlert`: AddTag A → displayed Healthy, target Degraded; advance 2.9 → still Healthy, no alerts; advance 0.2 → Degraded, one alert "db errors", count 1.
  - `ArchDeadServer.Monitoring.StatusSwitchesHalfwayWithoutAlert`: clear `Db_Bad` alert text (transition 10) → advance 4.9 → Healthy; 5.1 → Degraded.
  - `ArchDeadServer.Monitoring.StatusQueuedAcrossStates`: AddTag A, advance 1, AddTag B, advance 0.1 → displayed still Healthy and no alerts (B's event waits behind A's); advance 2 (past t=3) → displayed Unreachable, `GetAlerts()` = ["db gone", "db errors"] (newest first), count 2.
  - `ArchDeadServer.Monitoring.InfoAlertsNoBadge`: an Info alert → `GetAlerts().Num()==1`, `GetUnacknowledgedAlertCount()==0`.
  - `ArchDeadServer.Monitoring.AcknowledgeAndCap`: 60 alerts → `GetAlerts().Num()==50`, newest first; `AcknowledgeAlerts` → count 0; `OnAlertCountChangedNative` fired for each add and for the acknowledge.
  - `ArchDeadServer.Monitoring.AlertClockText`: an alert fired at SimTime 125 → `ClockText == "14:02"`.
  - `ArchDeadServer.Monitoring.NewServerUnreachableUntilEvent`: tag B → `late` displayed Unreachable; after 5.1 s (half of 10) → Healthy.
- [ ] **Step 2:** Build → expected compile failure.
- [ ] **Step 3: Implement** the pending event queue, the alerts, acknowledge and the console command (`FAutoConsoleCommandWithWorldAndArgs`, like `Investigation.AddTag`).
- [ ] **Step 4:** Build + test → green.
- [ ] **Step 5: Commit** `feat: monitoring alerts, displayed status timing and dump command`.

---

### Task 4: Formatting library and sparkline widget

**Files:**
- Create: `Public/MonitoringLibrary.h`, `Private/MonitoringLibrary.cpp`, `Public/MonitoringSparkline.h`, `Private/MonitoringSparkline.cpp`
- Test: `Private/Tests/MonitoringFormatTests.cpp`

**Interfaces:**
- Produces:
  - `UMonitoringLibrary : UBlueprintFunctionLibrary` (all BlueprintPure):
    - `static FText FormatMetric(const FServerSnapshot& Server, EServerMetric Metric);`
      - With `bHasData`: Uptime `"99.98%"` (2 decimals), ErrorRate `"12.4%"` (1 decimal), ResponseTime `"1840 ms"` (integer, no grouping) or `"timeout"` when `bResponseTimeout`, Health `"41"` (integer).
      - Without data: Uptime/ErrorRate `"no data"`, ResponseTime `"timeout"`, Health `"?"`.
    - `static FText StatusLabel(EServerStatus)` → "Healthy" / "Degraded" / "Down" / "Unreachable".
    - `static FLinearColor StatusColor(EServerStatus)` → the Global Constraints colors.
    - `static FLinearColor SeverityColor(EMonitoringAlertSeverity)` → Info muted, Warning Degraded color, Critical warn.
  - `namespace MonitoringSparkline { struct FSparklinePaths { TArray<TArray<FVector2D>> Solid; TArray<TArray<FVector2D>> Dashed; }; ARCH_OF_A_DEAD_SER_API FSparklinePaths ComputePaths(const TArray<float>& Samples, int32 Capacity, FVector2D Size, float MinRange); }`
    - Right-aligned: sample `i` of `N` sits at `x = Size.X * (Capacity - N + i) / (Capacity - 1)`.
    - The y range runs from the valid min to `max(validMax, min + MinRange)`; y is inverted so higher is up.
    - Consecutive valid samples form Solid runs.
    - A NaN run after a valid sample becomes a Dashed segment at the last valid height, spanning the NaN run.
    - Leading NaNs draw nothing.
  - `UMonitoringSparkline : UWidget`:
    - `UPROPERTY(EditAnywhere, BlueprintReadWrite) FLinearColor LineColor; float MinRange = 5.f; int32 Capacity = 600;`
    - `UFUNCTION(BlueprintCallable) void SetSamples(const TArray<float>& InSamples);`
    - It is backed by a small `SLeafWidget` whose `OnPaint` draws `ComputePaths` with `MakeLines`: solid in `LineColor`, dashed in muted (short segments, 3 px on / 3 px off).

- [ ] **Step 1: Write the failing tests:**
  - `ArchDeadServer.Monitoring.FormatMetrics`: each example string above; no-data and timeout variants.
  - `ArchDeadServer.Monitoring.SparklineRightAligned`: 3 samples, capacity 5, width 400 → x = 200, 300, 400.
  - `ArchDeadServer.Monitoring.SparklineNaNGapDashed`: `[1,2,NaN,NaN]` → 1 Solid run of 2 points and 1 Dashed segment at the y of 2.
  - `ArchDeadServer.Monitoring.SparklineDegenerateHistory`: empty → no paths; all NaN → no paths; one sample → 1 Solid run with 1 point; a flat `[3,3,3]` with MinRange 5 → all points at the same finite y.
- [ ] **Step 2:** Build → expected compile failure.
- [ ] **Step 3: Implement** the library, `ComputePaths` and the widget.
- [ ] **Step 4:** Build + test → green.
- [ ] **Step 5: Commit** `feat: monitoring formatting library and sparkline widget`.

---

### Task 5: Monitoring app class and desktop badge API

**Files:**
- Create: `Public/MonitoringApplication.h`, `Private/MonitoringApplication.cpp`
- Modify: `Private/OperatingSystemComponent.h/.cpp` (add `GetAppBadgeCount`), `Public/ApplicationDefinition.h` (add `BadgeColor`)
- Test: `Private/Tests/MonitoringApplicationTests.cpp`

**Interfaces:**
- Consumes: Tasks 2–3 subsystem API.
- Produces:
  - `UCLASS(Blueprintable) UMonitoringApplication : UApplicationBase`:
    - `GetServers()`, `GetHistory(ServerId, Metric)` and `GetAlerts()` forward to the subsystem.
    - Delegates `OnServersChanged`, `OnSampled`, `OnAlert` (dynamic + native) re-broadcast the subsystem's.
    - `Initialize` binds and calls `AcknowledgeAlerts()`; while it is bound, every new alert is acknowledged right after it arrives.
    - `OnClosing` unbinds.
    - Test seam: `InitializeForTest(UMonitoringSubsystem*)`.
  - `UOperatingSystemComponent`: `UFUNCTION(BlueprintPure, Category="Operating System") int32 GetAppBadgeCount(FName AppId) const;`
    - It finds the installed definition with that AppId.
    - Mail class → `GetUnreadMailCount()`; Monitoring class → `UMonitoringSubsystem::Get(this)->GetUnacknowledgedAlertCount()`; otherwise, or when not installed, 0.
    - `GetUnreadMailCount` is unchanged.
  - `UApplicationDefinition`: `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Presentation") FLinearColor BadgeColor;`. Its default is the Mail badge's current color, read from `WBP_DesktopIcon` before writing this (use unreal-mcp `get_properties`; if unreadable, use accent teal `(0.10,0.75,0.65)`).

- [ ] **Step 1: Write the failing tests:**
  - `ArchDeadServer.Monitoring.AppAcknowledgesOnOpen`: fire a Warning alert in the subsystem → count 1; create the app with `InitializeForTest` → count 0.
  - `ArchDeadServer.Monitoring.AppAcknowledgesLiveAlerts`: app bound, another alert fires → count 0 and the app's `OnAlertNative` fired once; after the app's `OnClosing`, a new alert → count 1.
- [ ] **Step 2:** Build → expected compile failure.
- [ ] **Step 3: Implement** the app, `GetAppBadgeCount` and `BadgeColor`.
- [ ] **Step 4:** Build + test → green. Relaunch the editor with the MCP server command.
- [ ] **Step 5: Commit** `feat: add monitoring app class and per-app desktop badge count`.

---

### Task 6: Editor — test content, app assets, registration and desktop badge

**Files (assets):**
- `DT_ServerStates`
- `BP_MonitoringApp` (parent `MonitoringApplication`)
- `DA_App_Monitoring`
- the player's placed `BP_ComputerScreen` instance in `MainOffice`
- `WBP_DesktopIcon`, `WBP_OSRoot`

**Interfaces:**
- Consumes: Tasks 1–5.
- Produces: test content per spec §7.8. All servers start Healthy with noise 3.

  | Row | Server (CardOrder) | Tag | Order | Status | Up / Err / Resp / Health | Trans. | Alert |
  |---|---|---|---|---|---|---|---|
  | `Web_Start` | test-web (1) | — | 0 | Healthy | 99.98 / 0.2 / 84 / 97 | 0 | — |
  | `Db_Start` | test-db (2) | — | 0 | Healthy | 99.95 / 0.4 / 110 / 95 | 0 | — |
  | `Db_Degrade` | test-db | `…Dashboard.Degrade` | 10 | Degraded | 99.1 / 12 / 1800 / 40 | 30 | Warning "test-db error rate above 10%", delay 10 |
  | `Db_Down` | test-db | `…Dashboard.Outage` | 20 | Down | 92 / 100 / 30000 (timeout) / 5 | 15 | Critical "test-db is down", delay 0 |
  | `Db_Recover` | test-db | `…Dashboard.Recover` | 30 | Healthy | 99.9 / 0.5 / 120 / 92 | 20 | Info "test-db recovered" |
  | `Cache_Start` | test-cache (3) | — | 0 | Healthy | 99.99 / 0.1 / 12 / 98 | 0 | — |
  | `Cache_Gone` | test-cache | `…Dashboard.Outage` | 20 | Unreachable | — | 0 | Critical "test-cache unreachable" |
  | `Cache_Recover` | test-cache | `…Dashboard.Recover` | 30 | Healthy | 99.9 / 0.2 / 15 / 96 | 20 | Info "test-cache recovered" |
  | `Auth_Start` | test-auth (4) | — | 0 | Healthy | 100 / 0 / 42 / 99 | 0 | — |
  | `Repl_On` | test-replacement (5) | `…Dashboard.NewServer` | 1 | Healthy | 100 / 0.1 / 60 / 98 | 20 | Info "test-replacement online" |

- [ ] **Step 1:** Create `DT_ServerStates` (row struct `/Script/arch_of_a_dead_ser.ServerStateRow`) with the 10 rows; verify all fields with `get_rows`.
- [ ] **Step 2:** Create `BP_MonitoringApp` and `DA_App_Monitoring` (Icon: reuse the existing app icon style, a tile with "M"; `BadgeColor` warn `(0.85,0.30,0.20)`). Verify with `get_properties`.
- [ ] **Step 3:** Find the placed `BP_ComputerScreen` instance with `ComputerId == Computer.Player` (`get_properties` on each instance). Append `DA_App_Monitoring` to its `ApplicationDefinitions` after Mail and Wiki. Verify the other 3 instances and the class default are unchanged.
- [ ] **Step 4: Rewire the desktop badge.**
  - In `WBP_DesktopIcon`, the badge count comes from `GetAppBadgeCount(Definition.AppId)` and its color from `Definition.BadgeColor`.
  - In `WBP_OSRoot`, bind `UMonitoringSubsystem.OnAlertCountChanged` → `RefreshDesktop` on Construct and unbind on Destruct. Wire `CreateEvent` by hand per the memory note.
  - Compile both clean.
- [ ] **Step 5:** Save the named paths and the level, run the tests, and commit: `feat: add monitoring test content, app assets and desktop badge`.

---

### Task 7: Editor — WBP_MonitoringApp UI and playtest

**Files (assets):** `/Game/Ui/Computer/Apps/WBP_ServerCard`, `/Game/Ui/Computer/Apps/WBP_MonitoringApp` (parent `ApplicationWidgetBase`)

**Interfaces:**
- Consumes: Task 5 app API, Task 4 library and sparkline.
- Produces the layout in spec §7.6:
  - `AlertBanner` (Border + TextBlock, hidden until an alert);
  - `CardsBox` (WrapBox, 2 cards per row at 900 px);
  - `EmptyText` ("No monitored systems", muted);
  - `EventLog` (VerticalBox, last 5 alerts, mono font `/Engine/EngineFonts/DroidSansMono` 11).
  - `WBP_ServerCard`:
    - a Border whose brush color = panel, with an outline in the status color when not Healthy;
    - a status dot (Image), name and status label;
    - a `UMonitoringSparkline` showing ErrorRate history;
    - a 2×2 grid of label + `FormatMetric` values.
    - Var `ServerId`; function `Refresh(Snapshot: FServerSnapshot, History: float array)`.

- [ ] **Step 1:** Build `WBP_ServerCard`'s tree and `Refresh`, using `StatusLabel` / `StatusColor` / `FormatMetric`. Compile clean.
- [ ] **Step 2: Build `WBP_MonitoringApp`.**
  - On `OnApplicationBound`, cast to `MonitoringApplication` and bind:
    - `OnServersChanged` → `RebuildCards` (clear and re-create cards in `GetServers` order, then `RefreshAll`);
    - `OnSampled` → `RefreshAll` (each card's `Refresh` with its snapshot and `GetHistory(id, ErrorRate)`);
    - `OnAlert` → `RefreshAlerts` (banner = newest Warning/Critical colored by `SeverityColor`; log = top 5 of `GetAlerts`).
  - Wire `CreateEvent` by hand, then call `RebuildCards` + `RefreshAlerts`.
  - Unbind on `OnApplicationUnbound`.
  - Compile clean.
- [ ] **Step 3:** Save the named paths, run the tests, and commit: `feat: add monitoring dashboard UI`.
- [ ] **Step 4: Playtest.** The user drives it. Checklist (spec §9):
  1. Only the player's workstation shows the Monitoring icon. It opens four green cards whose numbers jitter slightly each second.
  2. With the app open, `Investigation.AddTag Incident.Debug.Dashboard.Degrade` → test-db's error line climbs over ~30 s. At ~10 s the card turns amber, the warning banner appears and the log gets a line.
  3. Close the app, run `…Outage`, wait ~20 s. The desktop icon shows a red badge. Reopen it: the graphs show the slide that happened while closed, test-cache reads "no data"/"timeout" with a gray dashed line, test-db shows "timeout", and the badge clears.
  4. `…Recover` → both drift back to green, the log shows the recovery lines, and no badge appears. `…NewServer` → a fifth card appears reading "no data", then comes online.
  5. `Monitoring.Dump` prints all servers.
  6. The Mail badge and the Wiki work as before, and the other computers have no Monitoring icon.
