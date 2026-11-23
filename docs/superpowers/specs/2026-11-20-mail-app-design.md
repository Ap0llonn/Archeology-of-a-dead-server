# Mail App, Investigation State and In-OS Windows: Design

Date: 2026-11-20
Status: approved approach, awaiting doc approval
Related: [Terminal accessibility spec](../../design/terminal-accessibility-spec.md)

## 1. Intent

*Archaeology of a Dead Server* is an investigation game. The player plays a sysadmin digging through the computers of BCL Technologies, an old company, to understand why the `legacy01` server is unreachable, and to migrate it safely before anyone reboots it.

**Emails are hints.** They tell the player what's going on and point toward useful tools and sources, without giving away conclusions. Together with the future wiki, mail is how terminal commands get introduced in context (terminal spec §2.1, §5).

The Mail app is the **first real app** on the simulated OS. It must:
- prove the existing C++ app and window framework (`UApplicationBase`, `UApplicationWidgetBase`, `UApplicationDefinition`, `UWindowManager`) end to end;
- lay the shared groundwork the terminal, Command Notebook, wiki and Incident Manager will build on.

## 2. Goals

1. A Mail app the player opens from the desktop of a signed-in computer. It shows that computer's inbox (sender, subject, date, unread state) and the selected email's body.
2. All emails live in **one shared DataTable**. Each row lists the computer IDs whose inbox contains it (user decision).
3. Some emails **arrive mid-investigation**. A row can carry an arrival Gameplay Tag, and the email only appears once that tag has been reached. If the Mail app is open when it arrives, it appears live, marked unread.
4. A game-wide **investigation state** remembers tags reached and emails read, across logout, leaving the computer, closing apps and moving between computers.
5. **All app windows live inside the OS screen** (`WBP_OSRoot`), never directly on the game viewport. Windows have a title bar, can be dragged inside the OS screen, can be closed, and come to the front when clicked.
6. Reading an email is reported as an event, so the future Command Notebook can unlock commands whose `DiscoveryRequirement` points at that email (terminal spec §7.1). Mail itself knows nothing about commands.

## 3. Non-goals (this work)

- Composing, replying, forwarding, deleting, searching or sorting emails.
- Attachments.
- The terminal, Command Notebook, wiki and Incident Manager themselves. Only the shared state they'll need is built here.
- Saving investigation state to disk (save games). The state is centralized so this is easy later.
- Camera movement to the monitor.
- Window resizing, minimizing and maximizing.

## 4. Anti-goals (failure even if it "works")

- **Losing read state** when the player logs out, presses Esc or closes the app. "New email" would then lie.
- **Windows floating over the game world** after leaving the computer, or rendering outside the OS screen.
- **Hints that solve the puzzle.** This is a content concern, but the system must not force spoilers either. For example, it must not auto-list commands in the email UI.
- **Typos silently breaking story timing** (why plain text flags were rejected).
- **Mail coupled to the terminal.** Mail reports "read X"; other systems decide what that means.

## 5. Constraints and current state

- **Unreal Engine 5.8**, C++ module `arch_of_a_dead_ser` (UMG, Slate, SlateCore, Core, CoreUObject, Engine, InputCore). Blueprints are edited through the unreal-mcp toolset.
- **`UOperatingSystemComponent`** is on `BP_ComputerScreen`. It has session states Off/Locked/SignedIn, `TryLogin`, `LogOut`, `LaunchApplication(AppId)`, `CloseApplication`, `ApplicationDefinitions` (currently empty), and `OnApplicationsChanged` / `OnSessionStateChanged`. `LogOut` closes all windows and apps, and the app objects are destroyed. `StartOS` runs at BeginPlay.
- **`UApplicationManager`** creates one `UApplicationBase` instance per AppId, outered to the manager, whose outer is the OS component. The lifecycle runs Stopped → Running → Active and calls `Initialize`, `OnActivated`, `OnDeactivated` and `OnClosing`.
- **`UWindowManager` (the bug being fixed):** it creates its own `UCanvasPanel` and adds it to the player's viewport through `UGameViewportSubsystem`. App widgets go into that canvas, centered or fullscreen, with Z order by activation. There's no frame and no drag.
- **`WBP_OSRoot`** is created by `BP_Player.OpenComputer` (UI-only input, focus set by `FocusInput`) and removed by `BP_Player.ExitComputer`, which Esc or Log out triggers. Its tree is `ScreenRoot` (Overlay) → `Background` + `WidgetSwitcher` → `LoginCanvas` / `DesktopPage` (CanvasPanel holding `DesktopWatermark` and `Taskbar`).
- **Existing mail data:** `/Game/Features/Computers/DT_Mails` uses the **Blueprint** struct `ST_Mail` (subject, sender, body). It has three rows: `MissingPersonnel`, `StrangeNoises`, `FinalWarning`, and nothing references it. `BP_ComputerScreen` has an unused `MailList` (a single `ST_Mail`) and `ComputerOwner` ("Dave" on `BP_ComputerScreen_C_1`, the computer with password `Sam123`).
- Blueprint structs can't be used reliably from C++, which is why the struct moves to C++.

## 6. Approaches considered

### 6.1 Mail data source
| Option | Trade-off | Decision |
|---|---|---|
| **Shared DataTable, each row lists computer IDs** | All writing in one place, easy to localize; one row can reach many inboxes | **Chosen (user).** Each computer filters rows by its own ID. |
| Shared table plus a per-computer list of row names | Same central table, but inbox membership is scattered on level actors | Rejected by user |
| Emails typed inline on each placed computer | Simplest, but text is scattered, lost with the actor, and duplicated | Rejected |
| One mailbox data asset per character | Tidy per person, but shared emails are duplicated | Rejected |

The ID column is a **list** of IDs, so one company-wide email (for example "Missing Personnel") is one row.

*Builder's call (after review):* computer IDs are **Gameplay Tags** under `Computer.` (for example `Computer.Dave`), not free text. The anti-goal about typos (§4) applies to inbox membership as much as to arrival timing. A typo'd ID would silently hide an email. Tags make both sides (the placed computer and the table rows) pick from the same dropdown.

### 6.2 Mid-investigation arrival
| Option | Trade-off | Decision |
|---|---|---|
| **Gameplay Tag on the row, checked against the investigation state** | Data-driven, typo-proof dropdown, decoupled from whoever adds the tag; the same tags later gate terminal output and wiki pages | **Chosen** |
| Plain text flag names | Simpler, but typos fail silently | Rejected |
| Story code explicitly delivers email X | Flexible, but timing is hidden in logic, not visible in the table | Rejected |

### 6.3 Where read state lives
| Option | Trade-off | Decision |
|---|---|---|
| **Game-wide investigation state** | Survives logout, exit and app close; one place to save later; shared with the future Notebook and Incident Manager | **Chosen** |
| Inside the Mail app object | Simpler, but resets on logout because app objects are destroyed | Rejected |

### 6.4 Windows inside the OS screen
Only one sensible way: the OS screen provides a **window layer** canvas, and the window manager puts windows there instead of on the viewport. Keeping windows on the viewport and trying to sync their visibility with `WBP_OSRoot` was rejected: two separate roots break clipping, z-order with the taskbar, and focus under UI-only input.

## 7. Design

### 7.1 Overview

```
UInvestigationStateSubsystem (GameInstance subsystem, game-wide)
  ├─ reached tags            ← AddTag (Incident Manager / terminal / debug later)
  ├─ read emails (ComputerId, MailId)
  └─ events: OnTagAdded, OnMailRead

BP_ComputerScreen
  └─ UOperatingSystemComponent  (+ ComputerId)
        ├─ UApplicationManager → UMailApplication (+ link back to its OS)
        └─ UWindowManager  → hosts window frames in WBP_OSRoot.WindowLayer

DT_Mails (rows: FMailEntry, a C++ struct)
WBP_OSRoot
  └─ DesktopPage: desktop icons │ WindowLayer (canvas) │ Taskbar
        └─ WBP_AppWindowFrame (title bar, close) ⟶ app widget (e.g. WBP_MailApp)
```

### 7.2 Investigation state (new, C++)

`UInvestigationStateSubsystem : UGameInstanceSubsystem`. It's game-wide because the investigation spans every computer and survives level changes.

- **Tags:** `AddTag(FGameplayTag)`, `HasTag(FGameplayTag)`, `GetTags()`. Adding a tag that's already present does nothing. `OnTagAdded(Tag)` is a dynamic multicast delegate.
- **Mail read state:** `MarkMailRead(FGameplayTag ComputerId, FName MailId)`, `IsMailRead(ComputerId, MailId)`. `OnMailRead(ComputerId, MailId)` fires only on the first read.
  - Read state is **per computer and email**: the same company email can be unread on another machine, like a real inbox.
  - `OnMailRead` is the hook the future Notebook uses for `DiscoveryRequirement`. "Discovered" is global knowledge, so the Notebook treats any first read of email X as discovery.
- Everything is BlueprintCallable, so debug tools and Blueprints can add tags.
- No save or load in this work. Keep the data in plain `UPROPERTY` containers so a SaveGame can copy them later.
- Add `GameplayTags` to `PublicDependencyModuleNames`. Tags are declared in `Config/DefaultGameplayTags.ini` under an `Incident.` root (for example `Incident.Legacy01.DeletedExeFound`). The exact tag list belongs to the incident and story work. This work only needs one test tag (see §9).

### 7.3 Mail data (C++ struct, rebuilt table)

`FMailEntry : FTableRowBase`, BlueprintType:

| Field | Type | Notes |
|---|---|---|
| `Sender` | FText | |
| `Subject` | FText | |
| `Date` | FText | Display text, for example "March 14, 2016". Atmosphere only; the order comes from `SortOrder`. |
| `SortOrder` | int32 | Inbox order: higher is newer and shown first. Ties sort by row name. |
| `Body` | FText (multi-line) | |
| `ComputerIds` | FGameplayTagContainer | Inboxes this email belongs to (`Computer.*` tags). If empty, it's in no inbox (a draft). |
| `ArrivalTag` | FGameplayTag | If empty, it's present from the start. Otherwise it appears once the tag is reached. |

- The **row name is the MailId** (for example `MissingPersonnel`). It's stable and referenced by the future `DiscoveryRequirement`.
- `DT_Mails` is recreated on `FMailEntry` at the same path, keeping the three existing emails' text and row names. `ST_Mail` and the unused `MailList` variable on `BP_ComputerScreen` are deleted. `ComputerOwner` stays.

### 7.4 Computer identity

`UOperatingSystemComponent` gets `UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(Categories="Computer")) FGameplayTag ComputerId`, set per placed computer. Tags are declared in `Config/DefaultGameplayTags.ini` under `Computer.`. For the demo, `BP_ComputerScreen_C_1` (Dave's) gets `Computer.Dave`. Computers with no ID have an empty inbox and log a warning when Mail is launched. The arrival tag field likewise uses `meta=(Categories="Incident")`.

### 7.5 Apps know their OS

`UApplicationBase` gets `GetOperatingSystem()` (BlueprintPure). It returns the owning `UOperatingSystemComponent` through its outer chain, so apps can read `ComputerId` and the owner actor. No other framework change is needed for the app lifecycle.

### 7.6 Mail application (C++ logic, Blueprint UI)

`UMailApplication : UApplicationBase`
- `UPROPERTY(EditDefaultsOnly) TSoftObjectPtr<UDataTable> MailTable` is set in a Blueprint subclass `BP_MailApp`, so the table can be swapped without code.
- `Initialize`: loads the table, caches this computer's `ComputerId`, and subscribes to the subsystem's `OnTagAdded` and `OnMailRead`.
- `GetInbox()` returns `TArray<FMailListItem>` {MailId, Sender, Subject, Date, bRead}. It contains every row whose `ComputerIds` contains this computer and whose `ArrivalTag` is empty or reached, sorted by `SortOrder` descending.
- `GetMail(MailId)` returns the full `FMailEntry`.
- `OpenMail(MailId)` marks the email read (subsystem) and broadcasts `OnInboxChanged`.
- `GetUnreadCount()`.
- `OnInboxChanged` (dynamic multicast) fires when a tag adds a new email to this inbox or read state changes. A tag that adds no email to this inbox doesn't fire it.
- `OnClosing`: unsubscribes.

`WBP_MailApp : UApplicationWidgetBase`. `OnApplicationBound` casts `Application` to `UMailApplication`, binds `OnInboxChanged` and builds the list. `OnApplicationUnbound` unbinds.

Layout (two panes):
```
┌ Mail ─────────────────────────────────────── ✕ ┐
│ ● Unknown            │ From: Unknown             │
│   Do Not Open the D… │ Subject: Do Not Open the  │
│   Mar 14, 2016       │ Date: Mar 14, 2016        │
│──────────────────────│───────────────────────────│
│   Maintenance        │ Whatever you hear tonight,│
│   Strange Noises     │ do not open it. ...       │
│   Mar 02, 2016       │                           │
│──────────────────────│                           │
│   Security Dept.     │                           │
│   Missing Personnel  │                           │
└──────────────────────┴───────────────────────────┘
 ● = unread (bold sender/subject). Clicking a row opens it and marks it read.
 Empty inbox: "No messages." No selection: "Select a message."
```
Visual style matches the existing OS palette (dark navy, teal accent, Roboto).

### 7.7 Windows inside the OS screen (bug fix)

**Window layer.** `WBP_OSRoot.DesktopPage` gets a `WindowLayer` CanvasPanel (fills the page, above the watermark and desktop icons, below the `Taskbar`). On Construct, `WBP_OSRoot` calls `OS->SetWindowHost(WindowLayer)`. On Destruct it calls `OS->SetWindowHost(nullptr)`.

**`UWindowManager` changes:**
- Remove the viewport layer (`EnsureWindowLayer` / `UGameViewportSubsystem`).
- `SetHost(UCanvasPanel*)`. On a new host, re-add every existing window frame in its stored order and position. On a null host, remove the frames from their parent but keep them and their apps alive.
  - So pressing Esc leaves windows open "inside the computer", and they reappear when the player comes back. Log out still closes everything (existing behavior).
- `ShowWindow` with no host fails (returns false), as today when the layer can't be made.
- Windows are wrapped in a **frame**: the manager creates `WindowFrameClass` (a `UWindowFrameWidget` subclass) and puts the app widget in its content slot. Positions are frame positions.
- New windows open centered at the definition's `DefaultWindowSize`, each offset by 24px from the previous one so they don't stack exactly. `bDefaultFullscreen` fills the layer.

**`UWindowFrameWidget` (new C++ base) and `WBP_AppWindowFrame` (its look):**
- `BindWidget`: `TitleBar` (any widget), `TitleText` (TextBlock), `CloseButton` (Button), `Content` (NamedSlot or Border).
- Dragging the title bar moves the frame within the layer, clamped so at least the whole title bar stays inside the layer. Drag starts on left mouse down on `TitleBar` and uses mouse capture.
- A mouse down anywhere on the frame brings it to the front and activates its app (the existing `RequestActivation` path).
- `CloseButton` → `OS->CloseApplication(AppId)`.
- Title = the definition's `DisplayName`.

### 7.8 Desktop and launching

- `UApplicationDefinition` gets `UTexture2D* Icon` (optional).
- `WBP_OSRoot` builds one desktop icon (icon and name, double-click to launch) per entry in `OS->GetInstalledApplications()` (a new BlueprintPure call returning the registered definitions), in `ApplicationDefinitions` order, top-left column. Built on entering the desktop page.
- **Unread badge:** the Mail icon shows its unread count when greater than 0. Because the app object only exists while Mail runs, the badge uses a new BlueprintPure call on the OS, `GetUnreadMailCount()`. It computes the same filter as the inbox straight from the table and subsystem, and the desktop refreshes it on `OnTagAdded` / `OnMailRead`. The shared filter lives in one static helper used by both the app and the OS call.
- A new `DA_App_Mail` (`AppId = Mail`, `DisplayName = "Mail"`, `ApplicationClass = BP_MailApp`, `WidgetClass = WBP_MailApp`, default size 820×520) is added to `BP_ComputerScreen`'s OS component `ApplicationDefinitions` (class default, so every computer has Mail).

### 7.9 Content for the demo (builder may adjust)

- All three existing emails get `ComputerIds = [Computer.Dave]` and no arrival tag. SortOrder: MissingPersonnel 10, StrangeNoises 20, FinalWarning 30.
- One test email `TestArrival` for `Computer.Dave` with `ArrivalTag = Incident.Debug.TestMail`, to prove live arrival. It's removed or replaced when the real incident emails are written.
- The **real hint emails and their tags** (for example the arrival after the `(deleted)` executable is found) are story content written with the Incident Manager. Out of scope here.

## 8. Edge cases

- A tag is reached while Mail is closed: the email is simply in the inbox (unread) the next time Mail opens, and the desktop badge updates.
- A tag is reached while Mail is open but another email is being read: the list updates and the reading pane stays.
- The same email is on two computers: read state is separate per computer; `OnMailRead` fires once per computer.
- The OS screen closes (Esc) with Mail open: the frame leaves the screen, and the app and its selection survive. Coming back restores the window.
- Log out: windows and apps close (existing); read state persists (subsystem).
- A missing or invalid MailTable: Mail shows "No messages." and logs a warning.

## 9. Verification

- C++ automation tests (UE Automation, run through the AutomationTest toolset) for:
  - subsystem tags and read state, including first-read-only events;
  - inbox filtering: computer match, arrival tag gating, sort order;
  - unread count.
- Playtest checklist:
  1. On Dave's computer, sign in → the Mail icon shows an unread badge of 3. Double-click it → the window opens inside the OS screen with 3 emails, newest first.
  2. Open an email → its body shows and the unread dot clears; the badge count drops.
  3. Drag the window by its title bar; it stays inside the screen. Click a second window to bring it forward (once a second app exists, or by opening Mail and another definition).
  4. Esc → no windows float over the game. Come back → the window is where you left it.
  5. Log out and back in → the read emails are still read.
  6. Add `Incident.Debug.TestMail` (debug Blueprint call or console exec) → `TestArrival` appears live and unread.

## 10. Left to the builder

- Widget-level styling details, icon art (a placeholder is fine), and fonts within the existing palette.
- How to expose the debug tag add (a console command `Investigation.AddTag <Tag>`, or a Blueprint debug key) for testing.
- Exact C++ file layout, as long as it follows the module's existing Public/Private split.
- Whether `Content` in the frame is a NamedSlot or a Border filled at runtime.
