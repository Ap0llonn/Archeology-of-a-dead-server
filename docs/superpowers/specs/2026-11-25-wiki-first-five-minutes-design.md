# Wiki content: first 5 minutes

**Date:** 2026-11-25 · **Size:** small change (content only) · **Approved in chat**

## Intent
Write the real BCL Wiki pages the player needs in the first 5 minutes of the demo (see the
"BCL IT — Story Email Timeline" doc). The wiki is a hint source: it teaches commands in
context without giving answers. Amino has never heard of legacy01 before the incident, so no
page visible at start may mention it.

## Approaches
- **First 5 minutes only (chosen by user):** Home, New Hire Guide, Company Policies,
  Basic Commands, Server Troubleshooting. Matches the mail written so far.
- Whole demo (rejected for now): adds pages unlocked during the investigation
  (legacy01, Project Lift, deploy/test, VLAN). Comes in a later batch.

## Pages (all `AllComputers`, no arrival tag)
| Row | Category | Author | Updated | Purpose |
|---|---|---|---|---|
| Home | (none) | Nicolas | 2 years ago | Front page, links to the others |
| NewHireGuide | Getting Started | Dan | 5 years ago | First-day basics, who to ask; ends pointing to Monitoring |
| CompanyPolicies | Getting Started | BCL People & Culture | 4 years ago | The corporate welcome mail says policies are on the wiki |
| BasicCommands | IT Procedures | Dan | 6 years ago | Getting around: help, hostname, whoami, ls, clear (user request) |
| ServerTroubleshooting | IT Procedures | Dan | 8 years ago | Teaches uptime and ps aux, warns against reboot; no legacy01 |

## Decisions
- Remove `Onboarding` (replaced by NewHireGuide). Leave `LegacyServers` (debug-tag gated) and
  `RestrictedNotes` (Dave only) for later phases.
- Drop the dead `MigrationPlan2017` link and the `m.koval` author.
- The guide is 5 years old, so it names only people there then (Nicolas, Dave, Dan); other
  roles are named by function. (My call.)
- Basic Commands lists commands the terminal will have to support; none fire story events.

## Out of scope
Reaching `Incident.Opening.GuideRead` when the New Hire Guide is read (needs a small code
change, planned separately). Team Directory (would repeat the welcome mail).
