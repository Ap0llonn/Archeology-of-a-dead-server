# Monitoring App: Dense Server Table Redesign

Date: 2026-11-25
Status: awaiting approval
Builds on: [Monitoring app design](2026-11-20-monitoring-app-design.md) (simulation, states, alerts, badge are unchanged)

## Intent

The dashboard should feel like a real company's operations screen: **many servers, all visible at once**, with a
**company-wide summary** on top. legacy01 is old and forgotten. It is **not on the dashboard at the start**, and when
the incident happens it **appears first, on top of the list**, so the player wonders what this server is.

## Goals

1. A **global strip** at the top showing company uptime, average error rate, average response time, overall
   health, a status tally ("28 healthy · 1 degraded · 1 unreachable") and one global graph.
2. A **dense table** with one row per server: status dot, name, status word, uptime, error rate, response time,
   health and a small error-rate graph. About 30 rows fit with little or no scrolling at the default window size.
3. **About 30 fake servers** with believable names grouped by team and role (`pay-api-01`, `crm-db-01`,
   `hr-files-01`, `build-runner-04`, `mail-relay-02`, …). They start Healthy and hum along with light noise.
4. **legacy01**: a single gated row that appears on the incident tag, pinned first, Unreachable.

## Non-goals

- Services under hosts. The user dropped this: just many servers.
- Sorting by severity or clickable rows / a detail view. Order is fixed so rows never jump.
- legacy01's later states (recovery, migration). Authored with the story later.

## Anti-goals

- A dashboard that doesn't fit at a glance. If the player has to scroll to find the problem, the redesign failed.
  legacy01 on top guarantees the problem is visible.
- Unreachable servers pulling the global averages to zero. They are left out of the averages and counted in the tally.

## Approaches

| Option | Trade-off | Decision |
|---|---|---|
| **A. Global strip + dense table** | Every server's numbers and graph visible; reads like a real ops screen; rows are small | **Chosen by the user** |
| B. Global strip + tile grid (dot, name, health only) | Looks biggest (~40 tiles), but loses per-server numbers and graphs | Rejected |
| C. Keep big cards, scroll | Can't see everything at once | Rejected |

## Design

**Data (`DT_ServerStates`, no schema change).** About 30 new starting rows (empty `ActivationTag`, Healthy,
slightly different targets and noise each, so the table doesn't look copy-pasted). The four `test-*` servers are
removed; the `Incident.Debug.Dashboard.*` tags are retargeted onto two of the new servers (for example `crm-db-01`
degrades/goes down, `cache-02` goes unreachable) *(my call)*. `NewServer` is kept as is.

**legacy01.** One row: `ServerId=legacy01`, `CardOrder=-100` (always first), `ActivationTag=Incident.Legacy01.Start`,
`Status=Unreachable`, Critical alert "legacy01 not responding". It uses the existing rule "a server with only gated rows
appears when its first tag is reached": it comes online as "no data". The new tag `Incident.Legacy01.Start`
*(my name; whatever starts the incident adds it)* goes in `DefaultGameplayTags.ini`.

**Global metrics (C++, `UMonitoringSubsystem`).**
- `FMonitoringGlobalSnapshot GetGlobal() const`: mean Uptime, ErrorRate, ResponseTime and Health over servers with
  data (`bHasData`); counts per displayed status (Healthy / Degraded / Down / Unreachable, with a server that has no
  data counted as Unreachable); total server count.
- `TArray<float> GetGlobalHistory(EServerMetric) const`: sampled alongside each server, 600 samples, NaN when no
  server has data.
- `UMonitoringApplication` forwards both. `UMonitoringLibrary` gets a formatter for the tally text.

**UI (`WBP_MonitoringApp`).**
```
┌ Monitoring ──────────────────────────────────────────────────┐
│ ⚠ legacy01 not responding · 14:06                            │
│ COMPANY  Uptime 99.7%  Err 1.2%  Resp 140 ms  Health 88       │
│ ▁▁▁▁▁▁▁▁▁▂▃▅           28 healthy · 1 degraded · 1 unreachable│
│ SERVER         STATUS       UPTIME  ERR    RESP     HEALTH    │
│ ● legacy01     Unreachable  no data no data timeout  ?  - - - │
│ ● pay-api-01   Healthy      99.99%  0.1%   84 ms    97 ~~~~~  │
│ ● pay-api-02   Healthy      99.98%  0.2%   91 ms    96 ~~~~~  │
│   … ~30 rows in a scroll box …                                │
│ 14:06 legacy01 not responding · 14:02 …                       │
└───────────────────────────────────────────────────────────────┘
```
- A new compact row widget `WBP_ServerRow` replaces `WBP_ServerCard` in the list (card widget removed).
  Rows are ~20 px tall, monospace numbers, column header above, zebra striping; a non-Healthy row is tinted by
  its status color.
- Rows are built on `OnServersChanged` and updated in place on `OnSampled`.
- The alert banner and event log stay as they are, made more compact.
- The default window size goes from 900×620 to about 1000×720 *(my call)* so ~30 rows fit.

**Tests.** Add automation tests for the global snapshot: averages skip no-data servers, the tally counts each
displayed status, and the global history gives NaN when every server is unreachable.

## Left to the builder

The server names list, exact column widths, colors and font sizes within the Binux palette, and the row height.
