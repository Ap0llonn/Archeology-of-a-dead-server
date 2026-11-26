# Monitoring Dense Server Table Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn the monitoring dashboard into a company-wide strip plus a dense table of about 30 servers. legacy01 is hidden until the incident, then pinned on top.

**Architecture:** The simulation is unchanged. `UMonitoringSubsystem` gains a computed global snapshot and global history, built on demand from the per-server data. The app forwards them. The UI swaps the card wrap box for a header strip and a scroll box of compact `WBP_ServerRow` widgets. The servers and legacy01 are data rows in `DT_ServerStates`.

**Tech Stack:** UE 5.8 C++ (`arch_of_a_dead_ser` module, UE Automation tests), UMG Blueprints and DataTable edits through unreal-mcp.

**Spec:** `docs/superpowers/specs/2026-11-25-monitoring-dense-table-design.md` (builds on `docs/superpowers/specs/2026-11-20-monitoring-app-design.md`)

## Global Constraints

- Build and test commands, the editor-closed rule for C++ builds and the relaunch command are exactly as in `docs/superpowers/plans/2026-11-20-monitoring-app.md` ("Build and test commands"). Every test line must read `Result={Success}`.
- Read the memory note `unreal-mcp-graph-dsl-quirks` before any Blueprint work. Save only named asset paths, never save-all.
- The working tree has the user's uncommitted edits, including `WBP_MonitoringApp`, `WBP_ServerCard` and `DefaultGameplayTags.ini`. Stage only the files each task names. Never stage `BP_WoodDoor.uasset` or `IMC_MouseLook.uasset`. Before editing `WBP_MonitoringApp`, ask the user whether its uncommitted changes should be kept or committed first.
- No story knowledge in code: server names and tags live only in data and test data.
- Unreachable or no-data servers are left out of the global averages and counted as Unreachable in the tally.
- legacy01: `ServerId=legacy01`, `CardOrder=-100`, `ActivationTag=Incident.Legacy01.Start`, `Status=Unreachable`, Critical alert "legacy01 not responding", `AlertDelaySeconds=0`.
- Default window size: 1000×720.
- Palette and status colors: as in the 2026-11-20 plan (Healthy `(0.24,0.81,0.56)`, Degraded `(0.94,0.71,0.24)`, Down = warn, Unreachable = muted).

## Review Focus

1. **A server that just appeared has a shorter history than the others** (legacy01 or NewServer mid-session). The global graph must right-align every history (newest samples line up) and must not shift or crash. Test: `GlobalHistoryRightAligned` (Task 1).
2. **Every server unreachable or no servers at all.** Global values show "no data", the tally reads "0 healthy · N unreachable", and an empty table shows the history as all NaN, not 0. Tests: `GlobalAllUnreachable`, `GlobalEmpty` (Task 1), `FormatTally` (Task 2).
3. **A Down server with data.** It counts as Down in the tally and *is* included in the averages, since Down is reachable. Test: `GlobalCountsAndAverages` (Task 1).
4. **A server's status changes but its row order stays fixed.** When legacy01 appears, it is inserted at the top and the other rows don't reorder. Covered by the existing `CardOrder` sort and checked in the Task 4 playtest.
5. **The status tally follows the *displayed* status, not the target.** During Degrade, before the alert fires, the tally still says healthy, so the strip and the rows change together. Test: `GlobalTallyUsesDisplayedStatus` (Task 1).

---

### Task 1: Global snapshot and history in the subsystem

**Files:**
- Modify: `Source/arch_of_a_dead_ser/Public/MonitoringSubsystem.h`
- Modify: `Source/arch_of_a_dead_ser/Private/MonitoringSubsystem.cpp`
- Create: `Source/arch_of_a_dead_ser/Private/Tests/MonitoringGlobalTests.cpp`

**Interfaces:**
- Consumes: the existing `FServer` list, `MakeSnapshot`, `History[]`, `MonitoringTestData::AddState` / `MakeTestTable`.
- Produces:
  ```cpp
  USTRUCT(BlueprintType) struct FMonitoringGlobalSnapshot {
      float Uptime, ErrorRate, ResponseTimeMs, Health; // means over servers with bHasData
      bool bHasData;          // false when no server has data
      int32 ServerCount, HealthyCount, DegradedCount, DownCount, UnreachableCount;
  };
  UFUNCTION(BlueprintPure) FMonitoringGlobalSnapshot GetGlobal() const;
  UFUNCTION(BlueprintPure) TArray<float> GetGlobalHistory(EServerMetric Metric) const;
  ```
  All fields are `UPROPERTY(BlueprintReadOnly, Category="Monitoring")`.

- [ ] **Step 1: Write the failing tests** in `MonitoringGlobalTests.cpp`. Reuse a fixture like `MonitoringSubsystemTests::FFixture`, building tables with `AddState`:
  - `ArchDeadServer.Monitoring.GlobalCountsAndAverages`: there are three servers. `a` is Healthy (99, 1, 100, 90), `b` is Healthy (97, 3, 300, 70) and `c` is Down (50, 100, 0, 10), all starting rows. Assert `ServerCount==3`, `HealthyCount==2`, `DownCount==1`, `Uptime≈(99+97+50)/3`, `ErrorRate≈(1+3+100)/3`, `ResponseTimeMs≈400/3` and `Health≈170/3`.
  - `ArchDeadServer.Monitoring.GlobalAllUnreachable`: there are two starting rows, both Unreachable. Assert `bHasData==false`, `UnreachableCount==2`, `HealthyCount==0`, and the last sample of `GetGlobalHistory(ErrorRate)` is NaN.
  - `ArchDeadServer.Monitoring.GlobalEmpty`: use an empty table. Assert `ServerCount==0`, `bHasData==false` and `GetGlobalHistory(Uptime).Num()==0`.
  - `ArchDeadServer.Monitoring.GlobalHistoryRightAligned`: use `MakeTestTable()`. Add `Incident.Test.Monitoring.B`, which makes `late` appear with an empty history and `db` become Unreachable. Advance 6 s. Assert `GetGlobalHistory(Uptime).Num()==600`. Assert the last element ≈ the mean of `web`'s and `late`'s last Uptime samples (`late` has data past halfway of 10 s, so after 6 s), and that element 0 ≈ the mean of `web`'s and `db`'s element 0 (`late` has no sample that far back, and `db` still had data then).
  - `ArchDeadServer.Monitoring.GlobalTallyUsesDisplayedStatus`: use `MakeTestTable()` with `Db_Bad`'s `AlertText` set and `AlertDelaySeconds=3`. Add tag A and advance 1 s: `DegradedCount==0`, `HealthyCount==2`. Advance 2.1 s: `DegradedCount==1`.

- [ ] **Step 2:** Build and run `ArchDeadServer.Monitoring.Global`. Expected: the build fails (`GetGlobal` is undefined).

- [ ] **Step 3: Implement** `GetGlobal` and `GetGlobalHistory` in `MonitoringSubsystem.cpp`. Both are computed on demand, with no new member state.
  - `GetGlobal` loops over `MakeSnapshot` for each server. It counts the displayed `Status`, but a `!bHasData` server counts as Unreachable. It averages the four values over servers with `bHasData`.
  - `GetGlobalHistory`:
    - `N` = the longest server history for that metric.
    - For each output index `i` in `[0,N)`, use offset `k = N-1-i` from the end. Average the non-NaN values `History[len-1-k]` of servers with `len > k`.
    - If there are none, use NaN. Return oldest first.
  - Add one line per global value to `DumpToLog`.

- [ ] **Step 4:** Build and run all `ArchDeadServer` tests. Expected: all pass (existing tests plus 5 new ones).

- [ ] **Step 5: Commit.**
  ```bash
  git add Source/arch_of_a_dead_ser/Public/MonitoringSubsystem.h Source/arch_of_a_dead_ser/Private/MonitoringSubsystem.cpp Source/arch_of_a_dead_ser/Private/Tests/MonitoringGlobalTests.cpp
  git commit -m "feat: global monitoring snapshot and history"
  ```

---

### Task 2: App forwarding and global formatting

**Files:**
- Modify: `Public/MonitoringApplication.h`, `Private/MonitoringApplication.cpp`
- Modify: `Public/MonitoringLibrary.h`, `Private/MonitoringLibrary.cpp`
- Test: `Private/Tests/MonitoringFormatTests.cpp`, `Private/Tests/MonitoringApplicationTests.cpp`

**Interfaces:**
- Consumes: Task 1's `GetGlobal`, `GetGlobalHistory` and `FMonitoringGlobalSnapshot`.
- Produces:
  - `UMonitoringApplication::GetGlobal() const` and `GetGlobalHistory(EServerMetric) const` (BlueprintPure; empty or default when there's no subsystem).
  - `UMonitoringLibrary::FormatGlobalMetric(const FMonitoringGlobalSnapshot&, EServerMetric) -> FText`. It gives the same text as `FormatMetric` for the same numbers. With no data it shows "no data" for every metric (no "timeout"/"?" at company level).
  - `UMonitoringLibrary::FormatTally(const FMonitoringGlobalSnapshot&) -> FText`. The healthy count is always shown. Degraded, down and unreachable are shown only when >0, in that order, joined by `" · "`.

- [ ] **Step 1: Write the failing tests.**
  - `ArchDeadServer.Monitoring.FormatTally`:
    - (28,1,0,1) gives `"28 healthy · 1 degraded · 1 unreachable"`;
    - (3,0,0,0) gives `"3 healthy"`;
    - (0,0,1,2) gives `"0 healthy · 1 down · 2 unreachable"`.
  - `ArchDeadServer.Monitoring.FormatGlobalMetric`:
    - Uptime 99.7 gives `"99.70%"` and ResponseTime 140.4 gives `"140 ms"`;
    - `bHasData=false` gives `"no data"` for all four metrics.
  - `ArchDeadServer.Monitoring.AppForwardsGlobal`: through the existing app fixture, `GetGlobal().ServerCount` equals the subsystem's.
- [ ] **Step 2:** Build. Expected: the build fails (missing functions).
- [ ] **Step 3:** Implement the functions above. `FormatGlobalMetric` fills an `FServerSnapshot` and calls `FormatMetric` when it has data.
- [ ] **Step 4:** Build and run all `ArchDeadServer` tests. Expected: all pass.
- [ ] **Step 5: Commit.** `feat: forward and format global monitoring metrics` (stage only the files above).

---

### Task 3: Data: 30 servers, legacy01, debug retarget, window size

**Files (assets/config):** `Config/DefaultGameplayTags.ini`, `/Game/Features/Computers/DT_ServerStates`, `/Game/Features/Computers/Apps/DA_App_Monitoring`

**Interfaces:**
- Produces: about 30 starting rows and the legacy01 row (constraints above), plus the tag `Incident.Legacy01.Start`.

- [ ] **Step 1: Add the tag** `+GameplayTagList=(Tag="Incident.Legacy01.Start",DevComment="Incident begins: legacy01 appears on the monitoring dashboard")` to `DefaultGameplayTags.ini`, in sorted position. Stage only that line (`git add -p`), because the file has other uncommitted edits.
- [ ] **Step 2: Remove the `test-*` server rows and add the new servers** to `DT_ServerStates` through unreal-mcp.
  - Remove the `test-web`, `test-db`, `test-cache` and `test-auth` rows (keep `test-replacement` for `NewServer`).
  - Add about 30 starting rows, Healthy, with `CardOrder` in steps of 10 grouped by team. Names are `<team>-<role>-NN` across teams such as pay, crm, hr, web, auth, mail, build, files, backup, dns, vpn and print (for example `pay-api-01`, `crm-db-01`, `hr-files-01`, `build-runner-04`, `mail-relay-02`, `cache-02`).
  - Vary the targets per row so the table doesn't look copy-pasted:
    - uptime 99.90–100;
    - error 0.0–0.8;
    - response 8–220 ms (lower for db/cache, higher for api/web);
    - health 88–99;
    - noise 2–5.
- [ ] **Step 3: Retarget the debug states** to keep the existing debug tags working on the new servers.
  - `Degrade` goes onto `crm-db-01`, with the same values and timings as the old test-db row.
  - `Outage` goes onto `crm-db-01` (Down) and `cache-02` (Unreachable).
  - `Recover` restores both.
- [ ] **Step 4: Add the legacy01 row** with the values in Global Constraints and a 10 s transition. Set `DA_App_Monitoring.DefaultWindowSize` to 1000×720.
- [ ] **Step 5:** Run `Monitoring.Dump` in the editor (PIE). Expected: about 30 servers and no legacy01. Then run `Investigation.AddTag Incident.Legacy01.Start` and dump again. Expected: legacy01 is listed first.
- [ ] **Step 6:** Save the named assets, run the tests and commit: `feat: populate monitoring with company servers and legacy01`.

---

### Task 4: UI: global strip, dense table, playtest

**Files (assets):**
- Create: `/Game/Ui/Computer/Apps/WBP_ServerRow`
- Modify: `/Game/Ui/Computer/Apps/WBP_MonitoringApp`
- Delete: `/Game/Ui/Computer/Apps/WBP_ServerCard`, once nothing references it

**Interfaces:**
- Consumes: Task 2's app API (`GetServers`, `GetHistory`, `GetGlobal`, `GetGlobalHistory`, `GetAlerts`, the three events) and the library formatters.
- Produces:
  - **`WBP_ServerRow`**:
    - variable `ServerId`; function `Refresh(Snapshot: FServerSnapshot, History: float array, bOdd: bool)`;
    - a single horizontal row about 20 px tall: status dot, name (mono), status label, then Uptime, Err, Resp and Health (`FormatMetric`, mono 10, right-aligned fixed-width columns) and a `UMonitoringSparkline` about 90×16 showing ErrorRate;
    - zebra striping from `bOdd`; a background tinted with the status color at low alpha when not Healthy.
  - **`WBP_MonitoringApp`**, top to bottom:
    - `AlertBanner` (unchanged behavior, more compact);
    - `GlobalStrip`: a "COMPANY" label, four `FormatGlobalMetric` values, a `UMonitoringSparkline` (global ErrorRate, about 220×28) and `FormatTally` text;
    - a column header row;
    - `RowsBox` (a ScrollBox of `WBP_ServerRow`);
    - `EmptyText` ("No monitored systems");
    - `EventLog` (last 5 alerts, mono 10).

- [ ] **Step 1:** Ask the user about `WBP_MonitoringApp`'s uncommitted changes (Global Constraints) before touching it.
- [ ] **Step 2:** Build `WBP_ServerRow` and its `Refresh`. Compile clean.
- [ ] **Step 3: Rework `WBP_MonitoringApp`.**
  - Replace `CardsBox` with `GlobalStrip`, the header row and `RowsBox`.
  - `RebuildCards` becomes `RebuildRows` (clear, create one row per `GetServers` entry in order, then `RefreshAll`).
  - `RefreshAll` refreshes every row plus the global strip from `GetGlobal` and `GetGlobalHistory(ErrorRate)`.
  - Keep the existing bindings to `OnServersChanged`, `OnSampled` and `OnAlert`. Wire `CreateEvent` by hand per the memory note.
  - Compile clean.
- [ ] **Step 4:** Delete `WBP_ServerCard` once a reference check shows nothing uses it. Save the named paths, run the tests and commit: `feat: dense server table monitoring UI`.
- [ ] **Step 5: Playtest.** The user drives it.
  1. Open Monitoring on the player's workstation. About 30 rows are visible at 1000×720 with little or no scrolling, the numbers jitter each second, and the strip reads "N healthy". legacy01 is not there.
  2. Run `Investigation.AddTag Incident.Legacy01.Start`. legacy01 appears as the first row, reading "no data" / "timeout" / "?". The strip tally adds "1 unreachable", the Critical banner shows "legacy01 not responding", and the other rows don't move.
  3. `…Degrade`, `…Outage` and `…Recover` drive `crm-db-01` and `cache-02` as before. The global error graph rises and falls, and the tally changes when each alert fires.
  4. With the app closed, a new alert shows the badge, and reopening clears it. Mail and the Wiki work as before.
