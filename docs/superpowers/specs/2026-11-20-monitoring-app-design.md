# Monitoring Dashboard App: Design

Date: 2026-11-20
Status: approaches approved, builder check done, awaiting doc approval
Related: [Wiki app design](2026-11-20-wiki-app-design.md), [Mail app design](2026-11-20-mail-app-design.md), [Terminal accessibility spec](../../design/terminal-accessibility-spec.md)

## 1. Intent

The Monitoring app is BCL Technologies' server dashboard, installed **only on the player's workstation**. It is where the player **notices that something is wrong** and later **checks that their fixes worked**.

The demo's story beat (content for later, not this work): at the start everything is green; after a short tutorial, errors flash, the metrics degrade, and `legacy01` becomes unreachable. Later, the replacement server going healthy confirms the migration.

**The user's priority is systems first, content later.** This work delivers a dashboard that runs on any data, driven by investigation tags, and proves itself with fake test servers and debug tags. The real servers and story states are authored later.

## 2. Goals

1. A Monitoring app on the player's workstation, launched from the desktop like Mail and the Wiki, in a draggable in-OS window.
2. A **home view of server cards** (layout A, chosen from mockups): one card per server with its status, a sparkline, and four metrics (uptime, error rate, average response time, health score). An alert banner sits on top and a short event log at the bottom.
3. **Data-driven server states:** one DataTable where each row is one server in one state. Investigation tags decide which state is active. Adding a server or a state is a data row, not code.
4. **Metrics that degrade over time:** when a server enters a new state, its numbers drift toward the new targets over a time set on the row, with small noise so graphs look live.
5. **Always-on simulation:** metrics, history and alerts keep running while the app is closed. Opening the dashboard late still shows the slide that already happened.
6. **Alerts:** a state can raise an alert (banner + event log line). While the app is closed, the desktop icon shows an alert badge.
7. **Unreachable is distinct from Down:** an unreachable server shows "no data" / "timeout", not zeros.
8. **Fake test content** and `Incident.Debug.Dashboard.*` tags that push test servers through Degraded → Down/Unreachable → recovered.

## 3. Non-goals

- Writing the real servers and story states (`legacy01`, the replacement server, the tutorial). User authors them later.
- A per-server detail view (layout B). Cards are not clickable yet. A detail view can be added later on top of the same data.
- Terminal health-check commands. They will read the same subsystem later, but aren't built here.
- The Incident Manager. Something else adds tags; the dashboard only reacts to them.
- Acknowledging, silencing or dismissing alerts beyond what §7.7 describes.
- Saving monitoring history across sessions (SaveGame).
- Desktop toasts or sounds. The badge is the only out-of-app signal in this work.

## 4. Anti-goals

- **Numbers that jump.** A state change must read as a degradation, not a switch.
- **A dashboard that lies by accident.** Unreachable must never look like "0% errors, 0 ms".
- **Story knowledge in code.** No server names, tag names or thresholds hard-coded outside test data.
- **The app on other computers.** Only the player's workstation installs it.
- **Breaking Mail or the Wiki.** Desktop badge changes must keep the Mail unread badge working exactly as before.

## 5. Constraints and current state

- **Unreal Engine 5.8**, C++ module `arch_of_a_dead_ser`, Public/Private split, UE Automation tests under `Private/Tests`. Blueprint and asset work goes through unreal-mcp. Read the memory note `unreal-mcp-graph-dsl-quirks` first: never rewrite `BP_Player:EventGraph`, multi-output nodes need positional binds, `CreateEvent` delegate pins need manual wiring after `write_graph_dsl`, and the editor must be closed for C++ builds on Mac.
- **`UInvestigationStateSubsystem`** (GameInstance subsystem) holds reached tags: `AddTag`, `HasTag`, `GetTags`, `OnTagAdded` + `OnTagAddedNative`, and the `Investigation.AddTag` console command. Tags are only ever added.
- **App framework:** `UApplicationDefinition` (AppId, DisplayName, ApplicationClass, WidgetClass, Icon, DefaultWindowSize), `UApplicationBase` (`Initialize`, `OnClosing`, `GetOperatingSystem`), `UApplicationWidgetBase`. No framework change is needed for a new app.
- **Desktop badge today:** `UOperatingSystemComponent::GetUnreadMailCount()` feeds the Mail icon's badge in `WBP_OSRoot`, which refreshes the desktop on `OnContentRead`.
- **Player's workstation:** the user has set this placed computer's ComputerId to `Computer.Player`. The tag isn't in `Config/DefaultGameplayTags.ini` yet; add it there (DevComment "Player's workstation, MainOffice") and confirm the placed instance keeps it.
- **Placed computers** carry explicit `ApplicationDefinitions` overrides. The Monitoring app is added **only** to the player's placed instance, **not** to the `BP_ComputerScreen` class default.
- **Palette** matches the existing OS look (dark background, teal accent). Status colors: green Healthy, amber Degraded, red Down, gray Unreachable.

## 6. Approaches considered

### 6.1 Layout (chosen from mockups)
| Option | Trade-off | Decision |
|---|---|---|
| **A. Server cards + alert banner + event log** | All servers and all four metrics visible at once; the failing one stands out with no clicks | **Chosen** |
| B. Server list + selected-server detail graphs | Room for big charts, but only one server's graphs at a time | Rejected (possible later detail view) |
| C. Company-wide KPI wall + shared graph | Great for "something is wrong", weak for "which server" | Rejected |

### 6.2 Where the simulation lives
| Option | Trade-off | Decision |
|---|---|---|
| Inside the app (ticks only while open) | Simplest, but graphs start empty on open and no alert can fire while closed | Rejected |
| **Always-on `UMonitoringSubsystem`; app only displays** | History and alerts survive the app being closed; terminal can read it later; costs one small always-running tick | **Chosen** |
| Computed from tag timestamps (no tick) | Elegant, but needs tag timestamps and timers for mid-drift alerts, losing most of the savings | Rejected |

### 6.3 How state is chosen
The dashboard is driven by tags it listens to, the same pattern as Mail and Wiki arrival. A central manager pushing "dashboard state = server down" was considered and rejected: it would make the manager know about the dashboard. The Incident Manager only adds tags.

## 7. Design

### 7.1 Data: `FServerStateRow : FTableRowBase`

`DT_ServerStates` at `/Game/Features/Computers/DT_ServerStates`. The row name is unique and free-form (for example `TestDb_Degraded`).

| Field | Type | Notes |
|---|---|---|
| `ServerId` | FName | Groups rows into one server, for example `test-db`. |
| `DisplayName` | FText | Shown on the card. Taken from the active row, so a state may rename (rarely needed). |
| `CardOrder` | int32 | Card position, ascending; ties by ServerId. Taken from the server's starting row (§7.2). |
| `ActivationTag` | FGameplayTag (`Categories="Incident"`) | Empty means the starting state. |
| `StateOrder` | int32 | Among a server's rows whose tag is reached (or empty), the **highest StateOrder wins**. Recovery is just a later row with a higher order. |
| `Status` | `EServerStatus` | `Healthy`, `Degraded`, `Down`, `Unreachable`. |
| `UptimePercent` | float | Target, 0–100. |
| `ErrorRatePercent` | float | Target, 0–100. |
| `ResponseTimeMs` | float | Target. |
| `bResponseTimeout` | bool | When true, Response shows "timeout" instead of a number once the drift ends (the history still drifts toward `ResponseTimeMs`, so the graph climbs). For Down states. *(Builder check, my call.)* |
| `HealthScore` | float | Target, 0–100. Authored, not computed. |
| `TransitionSeconds` | float | Time to drift from the previous values to these targets. 0 = instant. Default 30. |
| `NoisePercent` | float | Random jitter as a fraction of each target, default 3. 0 = flat. |
| `AlertText` | FText | Empty = no alert when this state becomes active. |
| `AlertSeverity` | `EMonitoringAlertSeverity` | `Info`, `Warning`, `Critical`. |
| `AlertDelaySeconds` | float | Seconds after activation before the alert fires, so an alert can land mid-drift. Default 0. |

- A server is shown only if it has a starting row (empty `ActivationTag`) **or** at least one reached row. A server whose only rows are tag-gated appears when its first tag is reached (useful for the replacement server later).
- With **Unreachable**, the metric targets are ignored: values are "no data" (§7.4).
- Two rows for one server with the same StateOrder: the lower row name wins and a warning is logged once.

### 7.2 Pure resolver: `MonitoringStates` (namespace, testable without a world)

- `TArray<FServerStateSelection> ResolveActiveStates(const UDataTable* Table, const FGameplayTagContainer& ReachedTags)`: for each visible server, the winning row name and row, sorted by CardOrder then ServerId.
- `CardOrder` comes from the server's starting row if it has one, otherwise from its lowest-StateOrder row.

### 7.3 `UMonitoringSubsystem : UGameInstanceSubsystem, FTickableGameObject`

- Loads `DT_ServerStates` from a soft path set in project settings or a `UDeveloperSettings` (builder's call; a hard default path is fine).
- On `Initialize`: resolves states with the current tags; every server starts **settled** on its active row's targets (no drift at game start), with history pre-filled from those targets plus noise.
- Binds `UInvestigationStateSubsystem::OnTagAddedNative`. On a tag: re-resolve; for each server whose winning row changed, start a transition from its **current displayed values** to the new targets over `TransitionSeconds`, and schedule its alert after `AlertDelaySeconds`.
- **Tick** uses game time (pauses with the game) and keeps running while the player is away from the computer. It advances transitions (smoothstep ease), applies noise, and **samples once per second** into a ring buffer of **600 samples** (10 minutes) per metric per server.
- Noise is seeded per server so tests are repeatable.
- **Displayed status timing (user's decision):** the status a card shows (dot, word, border color) is **not** the row's status the moment the tag lands. It switches to the new row's Status **when that row's alert fires** (after `AlertDelaySeconds`), so the color, the banner and the badge change together, as "the monitoring system noticed". If the row has no alert, the displayed status switches **halfway through its transition** (at once when `TransitionSeconds` is 0). Recovery follows the same rule. If a newer state arrives before the switch, the pending switch still happens when its alert fires, then the newer state's own rule applies. `FServerSnapshot.Status` is this displayed status; the row's status is available as `TargetStatus`.
- **A server appearing for the first time** after initialization (its first reached row, no starting row) **comes online** *(my call; you didn't object)*: the card appears with an empty history and shows "no data", like Unreachable, then drifts from no data up to its targets over `TransitionSeconds`. Its sparkline starts drawing from that moment. A server with no history yet draws no line, just the empty box. Servers that are already visible when the game starts still begin settled with pre-filled history.
- Drifting out of "no data" (a new server, or leaving Unreachable with no earlier real values) starts from the targets' zero point: Uptime 0, Error rate 0, Response 0, Health 0, but values only display once the drift is past halfway (before that the card still reads "no data").

**Public API:**
- `TArray<FServerSnapshot> GetServers() const`: ServerId, DisplayName, Status, current Uptime/ErrorRate/ResponseTime/Health, `bHasData` (false for Unreachable).
- `TArray<float> GetHistory(FName ServerId, EServerMetric Metric) const`: oldest first. Unreachable samples are stored as NaN so graphs draw a gap or dashed flat line.
- `TArray<FMonitoringAlert> GetAlerts() const`: newest first, capped at 50. `FMonitoringAlert` = ServerId, Text, Severity, game-time timestamp shown as `HH:MM` in a fake in-world clock (builder's call how the clock is derived; a fixed start time like 14:00 plus elapsed game time is fine).
- `int32 GetUnacknowledgedAlertCount() const`, `void AcknowledgeAlerts()`. Only Warning and Critical alerts count; Info alerts (for example a recovery) appear in the event log but never raise the red badge. *(Builder check, my call.)*
- Delegates (dynamic + native mirror, same convention as Mail): `OnServersChanged` (a server's state or visibility changed), `OnSampled` (once per sample tick, for the UI to redraw), `OnAlert(FMonitoringAlert)`.
- Console command `Monitoring.Dump` prints every server's state and current values.
- Test seam: `InitializeForTest(UDataTable*, UInvestigationStateSubsystem*)` and `AdvanceForTest(float Seconds)`.

### 7.4 Unreachable and Down

- **Unreachable:** card status gray "Unreachable". Uptime and Error rate show "no data", Response shows "timeout", Health shows "?". The sparkline keeps the past values and continues as a gray dashed flat line from the moment it became unreachable.
- **Down:** the targets are authored as real numbers (for example uptime falling, error rate 100%), with `bResponseTimeout` set to show "timeout" for response. Down is reachable but failing; the numbers are shown.
- Leaving Unreachable: the transition starts from the last real values before it became unreachable.

### 7.5 App: `UMonitoringApplication : UApplicationBase`

A thin view over the subsystem: `Initialize` binds the subsystem's delegates and calls `AcknowledgeAlerts()`; `OnClosing` unbinds. It re-broadcasts `OnServersChanged`, `OnSampled` and `OnAlert` for the widget. While the app is open, new alerts are acknowledged as they arrive (the player is looking at them).

### 7.6 UI: `WBP_MonitoringApp`

```
┌ Monitoring ─────────────────────────────────────────── X ┐
│ ⚠ ALERT · test-db error rate above 10% · 14:02          │
│ ┌──────────────────────┐ ┌──────────────────────┐       │
│ │● test-web   Healthy  │ │● test-db   Degraded  │       │
│ │ ~~~~~~~~~~~~~~~~~~~~ │ │ ________/‾‾‾‾‾‾‾‾‾‾ │       │
│ │Uptime 99.98% Err 0.2%│ │Uptime 99.1% Err 12.4%│       │
│ │Resp 84 ms  Health 97 │ │Resp 1840 ms Health 41│       │
│ └──────────────────────┘ └──────────────────────┘       │
│ ┌──────────────────────┐ ┌──────────────────────┐       │
│ │● test-cache Unreach. │ │● test-auth  Healthy  │       │
│ │ ~~~~~- - - - - - - - │ │ ~~~~~~~~~~~~~~~~~~~~ │       │
│ │Uptime no data  ...   │ │Uptime 100%  Err 0.0% │       │
│ └──────────────────────┘ └──────────────────────┘       │
│ 14:02 test-db error rate 12.4%  ·  14:01 test-cache ... │
└──────────────────────────────────────────────────────────┘
```

- **Alert banner:** the newest Warning or Critical alert, colored by severity. Hidden when no alert has ever fired. It stays until a newer alert replaces it.
- **Cards** in a wrap box (2 columns at the default size, more if the window is wider), in CardOrder. Status dot and word colored by the displayed status (§7.3); the card border takes the status color when not Healthy. Values update on `OnSampled`; colors follow the displayed status, not thresholds.
- **Sparkline:** a new C++ `UMonitoringSparkline : UWidget` (Slate `OnPaint` with `MakeLines`) that takes a `TArray<float>` and a color. It draws the **error rate** history (the metric that best shows "something is wrong"; builder may add a toggle later). It scales to the data's min/max with a sensible floor so a flat line doesn't fill the box. NaN samples draw as a gray dashed line at the last valid height.
- **Event log:** the last ~5 alerts, newest first, monospace, `HH:MM text`, colored by severity.
- Window: `DA_App_Monitoring`, `AppId=Monitoring`, `DisplayName="Monitoring"`, `ApplicationClass=BP_MonitoringApp`, `WidgetClass=WBP_MonitoringApp`, size 900×620.

### 7.7 Desktop badge

- `UOperatingSystemComponent` gains `GetAppBadgeCount(FName AppId)` (BlueprintPure): Mail returns `GetUnreadMailCount()`; Monitoring returns `UMonitoringSubsystem::GetUnacknowledgedAlertCount()` when the app is installed on this computer, else 0; anything else 0. `GetUnreadMailCount` stays as-is.
- `WBP_OSRoot` uses `GetAppBadgeCount` for every icon. The Monitoring badge is red. It refreshes on the subsystem's `OnAlert` as well as on `OnContentRead` (existing).
- Opening the app acknowledges all alerts; the badge clears.

### 7.8 Test content

- `DT_ServerStates` ships with four fake servers: `test-web`, `test-db`, `test-cache`, `test-auth`, all starting Healthy.
- New tags under `Incident.Debug.Dashboard.` in `Config/DefaultGameplayTags.ini`:
  - `Degrade`: `test-db` → Degraded over 30 s (error rate 12%, response 1800 ms, health 40), Warning alert after 10 s.
  - `Outage`: `test-db` → Down over 15 s (Critical alert), `test-cache` → Unreachable instantly (Critical alert).
  - `Recover`: both back to Healthy over 20 s, Info alert.
  - `NewServer`: `test-replacement` appears (no starting row), Healthy.
- Automation tests use their own in-memory table, not `DT_ServerStates`.

## 8. Edge cases

- **Tags reached before the game starts the subsystem** (or many at once): servers settle on the final winning row with no drift at initialization; drifts only happen for tags reached after.
- **A new state arrives mid-drift:** the next transition starts from the current displayed values. A pending alert from the replaced state still fires (it was a real event).
- **Several servers change from one tag:** each transitions and alerts independently; alerts appear in delay order.
- **Empty or missing table:** no cards, a muted "No monitored systems" line, and one warning log.
- **App closed / player away from the computer / Esc:** simulation continues. **Game paused:** simulation pauses.
- **Logging out:** the app closes; the subsystem keeps running and alerts stay unacknowledged until the app is opened again.
- **App installed but the computer isn't the player's:** not possible by configuration; nothing in code checks the ComputerId.

## 9. Verification

**Automation tests (C++):**
- `MonitoringStates`: highest StateOrder wins; empty tag = start; gated-only server hidden until its tag; CardOrder sorting; tie warning.
- Subsystem with `AdvanceForTest`: settled at start; halfway through a transition values are between start and target; at the end they equal the targets (with noise 0); alert fires after its delay; displayed status switches exactly when the alert fires, or at half the transition when there's no alert; a newly appearing server starts with empty history and "no data", then comes online; mid-drift retarget starts from current values; unreachable produces NaN samples and `bHasData=false`; history caps at 600; acknowledge clears the count.
- Sparkline: NaN and flat-line handling, via a small pure helper that computes points.
- Mail badge regression: `GetAppBadgeCount("Mail")` equals `GetUnreadMailCount()`.

**Playtest checklist:**
1. The Monitoring icon shows only on the player's workstation and opens four green cards.
2. `Investigation.AddTag Incident.Debug.Dashboard.Degrade` with the app open: test-db slides over ~30 s; the warning banner and log line appear at ~10 s.
3. Close the app, add `Outage`, wait, come back: the badge shows, the graphs show the slide that happened while closed, test-cache reads "no data"/"timeout" with a dashed line; opening clears the badge.
4. `Recover` brings both back to green smoothly. `NewServer` adds a fifth card live.
5. Mail badge and Wiki still work as before; other computers have no Monitoring icon.

## 10. Left to the builder

- Exact widget hierarchy, spacing, fonts and status color values within the palette.
- How the table path is configured (developer settings vs hard default).
- How the in-world clock for alert timestamps is derived.
- Easing curve details, sparkline padding and min range.
- File layout within Public/Private; names of helper structs not listed here.
