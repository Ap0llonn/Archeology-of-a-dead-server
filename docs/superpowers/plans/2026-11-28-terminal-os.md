# Terminal OS (server room console) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A terminal-only computer in the server room where the player types commands or clicks discovered ones in a Command Notebook, connects to servers, and unlocks legacy01 once with a password from Dan's old email.

**Architecture:**
- `TerminalTypes.h` holds the row structs for two data tables: `DT_TerminalCommands` and `DT_TerminalHosts`.
- `TerminalInterpreter` is a set of pure functions: normalization, matching, discovery checks and building the notebook. It holds no state.
- `UTerminalOsComponent` owns the session: current host, password wait and transcript. It records discovery and unlocks in `UInvestigationStateSubsystem`.
- `UTerminalScreenWidgetBase` is the C++ base of `WBP_TerminalScreen`. It renders the screen, runs the click-to-type animation and keeps keyboard focus, so the Blueprint graph stays minimal.

**Tech Stack:** Unreal Engine 5.8 C++ (module `arch_of_a_dead_ser`), UMG, GameplayTags, UE Automation tests. Asset work goes through unreal-mcp.

**Spec:** `docs/superpowers/specs/2026-11-28-terminal-os-design.md`. Read it with this plan; spec §2 numbers are cited below as G1–G11.

## Global Constraints

- **Module and tests:**
  - Module `arch_of_a_dead_ser`, API macro `ARCH_OF_A_DEAD_SER_API`. Headers go in `Public/`, source in `Private/`.
  - Tests go in `Private/Tests/`, wrapped in `#if WITH_DEV_AUTOMATION_TESTS`. Flags are `EditorContext | EngineFilter` and test names start with `ArchDeadServer.Terminal.*`.
  - Build a test state with `NewObject<UInvestigationStateSubsystem>(NewObject<UGameInstance>())`, as in `InvestigationStateTests.cpp`.
- **Exact copy (from the spec):**
  - `Access denied: unauthorized.` for a denied host.
  - `Host not found: <name>.` for an unknown host, and for a host whose arrival tag hasn't been reached.
  - `Password:` as the prompt, then `Access denied.` for a wrong password and `Connected to legacy01.` (`Connected to <host>.`) on success.
  - `Command not recognized. Type 'help' to see available commands.` for unknown input.
  - `help` ends with the line `Other commands may work if you know them.`
- **Defaults:** `LocalHostName = "srv-console"`, `UserName = "amino"`. The local prompt is `amino@srv-console:~$ ` and the legacy01 prompt is `legacy01$ `.
- **Host keys:** the local host's key is `Local`; `Any` matches every host. Server host keys are the row names in `DT_TerminalHosts` (`legacy01`, `cache-01`, `cache-02`, `dns-01`, `dns-02`).
- **New tags** in `Config/DefaultGameplayTags.ini`:
  - `Incident.Legacy01.Connected` (first successful legacy01 login)
  - `Incident.Legacy01.ProcessesSeen` (`ps aux` run on legacy01)
  - `Incident.Test.Terminal` (automation tests only)
- **New content types** in `ContentTypes.h`: `Command = "Command"` for commands revealed by output or by typing, and `TerminalUsed = "TerminalUsed"` for entries the player has run, which clears the "new" flag. Both are recorded globally (`FGameplayTag()`).
- **Passwords:** trim spaces and compare case-insensitively. A password is never written to the transcript, and the notebook and `help` never show it.
- **Notebook typing animation:** 40 characters per second; any key or mouse click skips it.
- **Asset paths:**
  - Tables: `/Game/Features/Computers/DT_TerminalCommands`, `/Game/Features/Computers/DT_TerminalHosts`
  - Component: `/Game/Features/Computers/Terminal/AC_TerminalOs`
  - Widgets: `/Game/Ui/Computer/Terminal/WBP_TerminalScreen`, `/Game/Ui/Computer/Terminal/WBP_TerminalNotebookEntry`
  - Computer: `/Game/World/Components/BP_TerminalComputer`
- **Look:** classic console. Background `(0.008,0.009,0.010)`, text `(0.78,0.80,0.80)`, muted `(0.45,0.48,0.50)`, error `(0.85,0.30,0.20)`, "new" accent `(0.95,0.60,0.15)`. Use the engine's monospace font (`/Engine/EngineFonts/DroidSansMono`).
- **Unreal MCP and saving:**
  - Read the memory note `unreal-mcp-graph-dsl-quirks` before any Blueprint work.
  - Save only the asset paths named in this plan, never save-all, and never stage `Content/World/Components/BP_WoodDoor.uasset`.
  - The branch `wiki-app` has uncommitted user work. Stage only the files each task names.
- **No terminal app** is added to any `BP_ComputerScreen` or `DA_App_*`.

### Build and test commands

The editor must be **closed** for C++ builds. Quit it with `osascript -e 'tell application "UnrealEditor" to quit'`. Relaunch it with:

```bash
open -a "/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor.app" --args "$PWD/arch_of_a_dead_ser.uproject" -ExecCmds="ModelContextProtocol.StartServer"
```

**Build** (from the repo root):

```bash
"/Users/Shared/Epic Games/UE_5.8/Engine/Build/BatchFiles/Mac/Build.sh" arch_of_a_dead_serEditor Mac Development -Project="$PWD/arch_of_a_dead_ser.uproject" -WaitMutex
```

Expected: `Result: Succeeded`.

**Test:**

```bash
"/Users/Shared/Epic Games/UE_5.8/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PWD/arch_of_a_dead_ser.uproject" -ExecCmds="Automation RunTests ArchDeadServer;Quit" -unattended -nullrhi -nopause -nosplash -log -testexit="Automation Test Queue Empty"
grep "Test Completed. Result=" "$(ls -t "$HOME/Library/Logs/Unreal Engine/arch_of_a_dead_serEditor/"arch_of_a_dead_ser*.log | head -1)"
```

Expected: every line is `Result={Success}`. Run with `ArchDeadServer.Terminal` instead to run a single task's tests.

## Review Focus

1. **Enter on an empty line:** echo the prompt line with no error, like a real shell (G8 "never silent"). Test `ArchDeadServer.Terminal.EmptyInputEchoesPrompt` (Task 3).
2. **`connect` while already on legacy01:** answer `Already connected to legacy01. Type 'disconnect' first.` and stay put. A bare `connect` answers `Usage: connect <server>`. Test `ArchDeadServer.Terminal.ConnectEdgeCases` (Task 3).
3. **Leaving mid-password and coming back:** `Boot()` cancels the password wait, returns to the local prompt and clears the transcript. Discoveries and the unlock survive. Test `ArchDeadServer.Terminal.BootResetsSession` (Task 3).
4. **A mail read on Dan's computer while the console screen exists:** the notebook updates live. Test `ArchDeadServer.Terminal.NotebookRefreshesOnRead` (Task 3).
5. **Odd spacing and case** (`"  PS   AUX "`, `"Connect LEGACY01"`): both still match. Test `ArchDeadServer.Terminal.NormalizeAndMatch` (Task 2), with the connect case covered in `ConnectEdgeCases` (Task 3).

---

### Task 1: Terminal row types, content types, tags, any-computer read query

**Files:**
- Create: `Public/TerminalTypes.h`
- Modify: `Public/ContentTypes.h` (add `Command`, `TerminalUsed`)
- Modify: `Public/InvestigationStateSubsystem.h`, `Private/InvestigationStateSubsystem.cpp` (add `IsContentReadAnywhere`)
- Modify: `Config/DefaultGameplayTags.ini` (the three tags in Global Constraints)
- Modify test: `Private/Tests/InvestigationStateTests.cpp`

**Interfaces:**
- Produces:
  - `UENUM(BlueprintType) enum class ETerminalHostAccess : uint8 { Denied, Password };`
  - `USTRUCT(BlueprintType) FTerminalCommand : FTableRowBase` (row name = CommandId), fields, all `EditAnywhere, BlueprintReadOnly`:
    - `FName Host = "Local"`; `FString Command`; `TArray<FString> Aliases`
    - `FText Description`; `FText Output` (MultiLine)
    - `FText AltOutput` (MultiLine) and `FGameplayTag AltOutputTag` (`Categories="Incident"`)
    - `bool bAlwaysKnown = false`
    - `TArray<FName> RevealedBy` (keys like `Mail/Dan_Legacy01Access`, `Wiki/ServerTroubleshooting`)
    - `TArray<FName> RevealsCommands`; `FGameplayTag ReachesTag`; `FText SourceLabel`
  - `USTRUCT(BlueprintType) FTerminalHost : FTableRowBase` (row name = host key): `ETerminalHostAccess Access = Denied`; `FString Password`; `FGameplayTag ArrivalTag`; `FText Banner` (MultiLine); `FGameplayTag UnlockTag`.
  - `UENUM(BlueprintType) enum class ETerminalLineKind : uint8 { Input, Output, Error, System };`
  - `USTRUCT(BlueprintType) FTerminalLine { FText Text; ETerminalLineKind Kind; }`
  - `USTRUCT(BlueprintType) FTerminalNotebookEntry { FName CommandId; FString Command; FText Description; FText SourceLabel; bool bNew; }`
  - `bool UInvestigationStateSubsystem::IsContentReadAnywhere(FName ContentType, FName ContentId) const` (`BlueprintPure`): true if the key is in any bucket, global or per computer.

- [ ] **Step 1: Write the failing test** `ArchDeadServer.Investigation.ContentReadAnywhere`:
  - `MarkContentRead(Mail, "M1", Computer.Dan)`, then `IsContentReadAnywhere(Mail, "M1")` is true.
  - `IsContentReadAnywhere(Mail, "M2")` is false.
  - `MarkContentRead(Wiki, "W1", FGameplayTag())`, then `IsContentReadAnywhere(Wiki, "W1")` is true.
  - `IsContentReadAnywhere(Mail, "W1")` is false (the type matters).
- [ ] **Step 2: Build and run `ArchDeadServer.Investigation`.** Expected: compile error, `IsContentReadAnywhere` not found.
- [ ] **Step 3: Add the types, constants, tags and `IsContentReadAnywhere`** (a loop over `ReadContent` values using `MakeKey`).
- [ ] **Step 4: Build and run `ArchDeadServer.Investigation`.** Expected: all `Result={Success}`.
- [ ] **Step 5: Commit** the files above: `feat: terminal row types and any-computer read query`.

### Task 2: TerminalInterpreter (pure matching, discovery, notebook)

**Files:**
- Create: `Public/TerminalInterpreter.h`, `Private/TerminalInterpreter.cpp`
- Create test data: `Private/Tests/TerminalTestData.h` (`MakeTestCommandTable()`, `MakeTestHostTable()`, `Tag()`)
- Create test: `Private/Tests/TerminalInterpreterTests.cpp`

**Interfaces:**
- Consumes: Task 1 types and `IsContentReadAnywhere`.
- Produces (namespace `TerminalInterpreter`):
  - `FString Normalize(const FString& Raw)`: trim, lower-case, collapse runs of whitespace to one space.
  - `bool HostMatches(FName RowHost, FName CurrentHost)`: equal, or `RowHost == "Any"`.
  - `FName FindCommand(const UDataTable* Commands, FName CurrentHost, const FString& Normalized)`: the CommandId whose normalized `Command` or alias equals the input on a matching host, or `NAME_None`. Rows are tried in table order, first match wins.
  - `bool IsDiscovered(FName CommandId, const FTerminalCommand& Row, const UInvestigationStateSubsystem& State)`: true when any of these holds:
    - `bAlwaysKnown`;
    - any `RevealedBy` key `Type/Id` passes `IsContentReadAnywhere`;
    - `IsContentRead(Command, CommandId, {})`.
  - `TArray<FTerminalNotebookEntry> BuildNotebook(const UDataTable* Commands, FName CurrentHost, const UInvestigationStateSubsystem& State)`:
    - Contains the discovered rows on a matching host, sorted by `SourceLabel` then table order.
    - Always-known rows come first, under the label `Basics` when `SourceLabel` is empty.
    - `bNew` = discovered, and not `bAlwaysKnown`, and not `IsContentRead(TerminalUsed, Id, {})`.
  - `FText ResolveOutput(const FTerminalCommand& Row, const UInvestigationStateSubsystem& State)`: `AltOutput` once `AltOutputTag` is reached and `AltOutput` isn't empty, else `Output`.

Test table (`TerminalTestData.h`):

| Row | Host | Command | Aliases | Known | RevealedBy | Reveals | Notes |
|---|---|---|---|---|---|---|---|
| Help | Any | help | | ✓ | | | |
| LsLocal | Local | ls | | ✓ | | | |
| ConnectLegacy | Local | connect legacy01 | ssh legacy01 | | Mail/DanPw | | |
| Uptime | legacy01 | uptime | | | Wiki/Troubleshoot | | SourceLabel "Server Troubleshooting" |
| Ps | legacy01 | ps aux | ps, services | | Wiki/Troubleshoot | Inspect, Curl | ReachesTag `Incident.Legacy01.ProcessesSeen`, AltOutput "ALT" after `Incident.Test.Terminal` |
| Inspect | legacy01 | inspect 1042 | ls -l /proc/1042/exe | | | | |
| Curl | legacy01 | curl localhost:8080 | test inventory-sync | | | | |

Hosts: `legacy01` (Password `Sync2016`, ArrivalTag `Incident.Test.Terminal`, UnlockTag `Incident.Legacy01.Connected`, Banner "legacy01 test banner") and `cache-01` (Denied).

- [ ] **Step 1: Write the failing tests:**
  - **`NormalizeAndMatch`:**
    - `Normalize("  PS   AUX ") == "ps aux"`.
    - `FindCommand(T, "legacy01", "ps aux")`, `"ps"` and `"services"` each return `Ps`.
    - `FindCommand(T, "Local", "ps aux")` returns `NAME_None` (wrong host).
    - `FindCommand(T, "legacy01", "help")` returns `Help` (Any host).
    - `FindCommand(T, "legacy01", "ls -l /proc/1042/exe")` returns `Inspect`.
  - **`DiscoverySources`:**
    - On a fresh state, `ConnectLegacy` isn't discovered.
    - After `MarkContentRead(Mail, "DanPw", Computer.Dan)` it is.
    - `Uptime` is discovered after a global `Wiki/Troubleshoot` read.
    - `Inspect` is discovered after `MarkContentRead(Command, "Inspect", {})`.
  - **`NotebookFiltersAndFlags`:**
    - Local on a fresh state: the CommandIds are exactly `[Help, LsLocal]`, all `bNew == false`.
    - After the `Mail/DanPw` read: `ConnectLegacy` is present with `bNew == true`.
    - After `MarkContentRead(TerminalUsed, "ConnectLegacy", {})`: `bNew == false`.
    - The legacy01 notebook never contains `LsLocal`.
  - **`AltOutput`:** `ResolveOutput(Ps)` is the normal output, and becomes `"ALT"` after `AddTag(Incident.Test.Terminal)`.
- [ ] **Step 2: Build and run `ArchDeadServer.Terminal`.** Expected: compile failure (namespace missing).
- [ ] **Step 3: Implement `TerminalInterpreter`** with the signatures above.
- [ ] **Step 4: Build and run `ArchDeadServer.Terminal`.** Expected: all `Result={Success}`.
- [ ] **Step 5: Commit**: `feat: terminal interpreter (matching, discovery, notebook)`.

### Task 3: UTerminalOsComponent (session, connect, password, built-ins)

**Files:**
- Create: `Public/TerminalOsComponent.h`, `Private/TerminalOsComponent.cpp`
- Create test: `Private/Tests/TerminalOsComponentTests.cpp`

**Interfaces:**
- Consumes: Task 2 functions and Task 1 types.
- Produces: `UCLASS(Blueprintable, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent)) UTerminalOsComponent : UActorComponent`.
  - **Properties** (`EditAnywhere`): `UDataTable* Commands`, `UDataTable* Hosts`, `FString LocalHostName = "srv-console"`, `FString UserName = "amino"`.
  - **Actions** (`BlueprintCallable`):
    - `void Boot()`: clears the transcript, sets host `Local`, cancels any password wait, adds a `System` banner line `BCL server room console. Type 'help' to get started.`, then broadcasts.
    - `void SubmitInput(const FString& Raw)`
  - **Queries** (`BlueprintPure`):
    - `TArray<FTerminalNotebookEntry> GetNotebook() const`
    - `const TArray<FTerminalLine>& GetTranscript() const`
    - `FString GetPrompt() const`
    - `bool IsAwaitingPassword() const`
    - `FName GetCurrentHost() const`
  - **Events:** `UPROPERTY(BlueprintAssignable) FTerminalChanged OnTranscriptChanged, OnNotebookChanged;` (dynamic, no params), plus native mirrors `FSimpleMulticastDelegate OnTranscriptChangedNative, OnNotebookChangedNative`.
  - `void InitializeForTest(UDataTable* InCommands, UDataTable* InHosts, UInvestigationStateSubsystem* InState)`: binds and calls `Boot()`. `BeginPlay` binds the game instance's subsystem the same way. The component subscribes to `OnContentReadNative` and `OnTagAddedNative` and broadcasts `OnNotebookChanged`.

**`SubmitInput` rules, in order:**
1. **Awaiting a password:**
   - Append nothing for the typed text; the `Password:` line is already shown, and the result line below is the visible response.
   - If `Normalize(Raw) == Normalize(Host.Password)`, `AddTag(UnlockTag)` and connect.
   - Otherwise append `Error` line `Access denied.` and return to the previous host.
   - Stop here.
2. **Echo:** append an `Input` line `<prompt><Raw trimmed>`. If the normalized input is empty, stop here.
3. **Track the row:** `Id = FindCommand(...)`. If found:
   - `MarkContentRead(Command, Id, {})` and `MarkContentRead(TerminalUsed, Id, {})`;
   - mark every `RevealsCommands` entry as `Command/<Id>`;
   - `AddTag(ReachesTag)`.
4. **Built-ins** (checked on the normalized text):
   - `help`: list the `GetNotebook()` commands as `  <command>  <description>`, then `Other commands may work if you know them.`
   - `clear`: empty the transcript.
   - `hostname`: the current host name.
   - `whoami`: `UserName`.
   - `connect <x>` / `ssh <x>`: connect rules below.
   - Bare `connect` / `ssh`: `Usage: connect <server>`.
   - `disconnect` / `exit` / `logout`: on a server, append `Connection to <host> closed.` and go back to `Local`. On `Local`, `Not connected to a server.`
5. **Otherwise:** a matched row appends `ResolveOutput` as `Output` lines (split on `\n`). No match gives the `Error` line `Command not recognized. Type 'help' to see available commands.`

**Connect rules** (the host name is normalized):
- Already on a server → `Already connected to <host>. Type 'disconnect' first.`
- No row, or `ArrivalTag` not reached → `Host not found: <x>.`
- `Denied` → `Access denied: unauthorized.`
- `Password` with `UnlockTag` already reached → connect.
- Otherwise set awaiting-password and append `System` line `Password:`.

**Connecting:** set the host, append `Connected to <host>.` plus `Banner`, then broadcast both events.

- [ ] **Step 1: Write the failing tests** (use `TerminalTestData` and reach `Incident.Test.Terminal` unless a test says otherwise):
  - **`ConnectFlow`:**
    - `connect cache-01` gives the last line `Access denied: unauthorized.`
    - `connect nowhere` gives `Host not found: nowhere.`
    - `connect legacy01` leaves `IsAwaitingPassword()` true.
    - `SubmitInput("wrong")` gives `Access denied.`, with host `Local`.
    - `connect legacy01`, then `"  SYNC2016 "` gives host `legacy01`, prompt `legacy01$ `, and `Incident.Legacy01.Connected` reached.
    - After that, no line text in the transcript contains `sync2016` (case-insensitive).
    - `disconnect`, then `connect legacy01` connects with no password prompt.
  - **`HostNotFoundBeforeArrival`:** without `Incident.Test.Terminal`, `connect legacy01` gives `Host not found: legacy01.` and not awaiting a password. After `AddTag`, it prompts for the password.
  - **`ConnectEdgeCases`:**
    - Bare `connect` gives `Usage: connect <server>`.
    - On legacy01, `connect legacy01` gives `Already connected to legacy01. Type 'disconnect' first.`
    - `Connect LEGACY01` from `Local` prompts for the password.
  - **`UnknownAndTypedDiscovery`:**
    - `foo` gives the exact unknown-command line.
    - On legacy01, an undiscovered `inspect 1042` prints its output, and then `Inspect` is in `GetNotebook()` with `bNew == false`.
  - **`OutputReveals`:** on legacy01, `ps` adds `Inspect` and `Curl` to the notebook with `bNew == true`, and `Incident.Legacy01.ProcessesSeen` is reached (`ReachesTag`); it was not reached before `ps`.
  - **`HelpListsOnlyDiscovered`:** on a fresh Local session, the `help` output (the `Output`-kind lines only, not the echoed input) contains `help` and `ls` and the closing line, but not `connect legacy01`.
  - **`EmptyInputEchoesPrompt`:** `SubmitInput("   ")` appends exactly one `Input` line, `amino@srv-console:~$ `, and no `Error` line.
  - **`BootResetsSession`:**
    - `connect legacy01`, then `Boot()`: not awaiting a password, host `Local`, transcript length 1 (the banner).
    - After a successful unlock, `Boot()` keeps `Incident.Legacy01.Connected`.
  - **`NotebookRefreshesOnRead`:** with a counter on `OnNotebookChangedNative`, `State->MarkContentRead(Mail, "DanPw", Computer.Dan)` raises it by at least 1.
- [ ] **Step 2: Build and run `ArchDeadServer.Terminal`.** Expected: compile failure (class missing).
- [ ] **Step 3: Implement `UTerminalOsComponent`** per the rules above.
- [ ] **Step 4: Build and run all `ArchDeadServer`.** Expected: all `Result={Success}`, with the existing tests unchanged.
- [ ] **Step 5: Commit**: `feat: terminal OS component (connect, password, built-ins)`.

### Task 4: Terminal screen widget base (rendering, click-to-type, focus)

**Files:**
- Create: `Public/TerminalScreenWidgetBase.h`, `Private/TerminalScreenWidgetBase.cpp`
- Create: `Public/TerminalNotebookEntryWidget.h`, `Private/TerminalNotebookEntryWidget.cpp`
- Create test: `Private/Tests/TerminalTypingTests.cpp`

**Interfaces:**
- Consumes: the Task 3 component API.
- Produces:
  - **`UTerminalScreenWidgetBase : UUserWidget`** (Abstract, Blueprintable):
    - `BindWidget`: `UScrollBox* TranscriptBox`, `UTextBlock* PromptLabel`, `UEditableText* InputBox`, `UScrollBox* NotebookList`.
    - `EditAnywhere`: `TSubclassOf<UTerminalNotebookEntryWidget> EntryClass`, `FSlateFontInfo ConsoleFont`, and the colors from Global Constraints.
    - `UFUNCTION(BlueprintCallable) void BindTerminal(UTerminalOsComponent* Terminal)`: subscribes to both events, rebuilds both panels and focuses `InputBox`.
    - `void PlayNotebookEntry(FName CommandId)`: ignored while a password is awaited or an animation is running.
    - `InputBox` commit with `ETextCommit::OnEnter` calls `SubmitInput` and clears the box. `InputBox->SetIsPassword(IsAwaitingPassword())` is set on every refresh.
    - While a password is awaited, the notebook entries are disabled.
    - The transcript scrolls to the end on change.
  - **`UTerminalNotebookEntryWidget : UUserWidget`**:
    - `BindWidget`: `UButton* EntryButton`, `UTextBlock* CommandText`, `UTextBlock* DescriptionText`, `UWidget* NewBadge`.
    - `void SetEntry(const FTerminalNotebookEntry&, UTerminalScreenWidgetBase* Owner)`: the click calls `Owner->PlayNotebookEntry`.
  - **`struct FTerminalTypingAnimation`** (plain C++, in `TerminalScreenWidgetBase.h`), driven from `NativeTick`, so it can be tested without a world:
    - `void Start(const FString& Text, float CharsPerSecond = 40.f)`
    - `bool Tick(float Dt)`: returns true when finished.
    - `void Skip()`
    - `FString Visible() const`
    - `bool IsActive() const`

  On finish, the widget sets `InputBox` to the full text and calls `SubmitInput(Text)`. `NativeOnKeyDown` and `NativeOnMouseButtonDown` call `Skip()` during an animation.

  Group headers in the notebook are `UTextBlock`s created in code, one each time the `SourceLabel` changes.

- [ ] **Step 1: Write the failing test** `ArchDeadServer.Terminal.TypingAnimation`:
  - `Start("ps aux", 40)` then `Tick(0.05f)` gives `Visible() == "ps"`.
  - `Tick(1.0f)` returns true and `Visible() == "ps aux"`.
  - A new `Start` then `Skip()` gives `Visible()` as the full text and `IsActive() == false`.
- [ ] **Step 2: Build and run `ArchDeadServer.Terminal.TypingAnimation`.** Expected: compile failure.
- [ ] **Step 3: Implement both widget classes and `FTerminalTypingAnimation`.**
- [ ] **Step 4: Build and run all `ArchDeadServer`.** Expected: all `Result={Success}`.
- [ ] **Step 5: Commit**: `feat: terminal screen widget base with click-to-type`.

### Task 5: Data tables, Dan's password mail, wiki reveal keys

Editor open, with the unreal-mcp server running.

**Files:**
- Create: `/Game/Features/Computers/DT_TerminalCommands` (row struct `FTerminalCommand`), `/Game/Features/Computers/DT_TerminalHosts` (row struct `FTerminalHost`)
- Modify: `/Game/Features/Computers/DT_Mails` (add one row)

**Rows in `DT_TerminalCommands`**, with placeholder output; final text comes later:
- **Always known:**
  - `Help` (Any)
  - `Clear` (Any)
  - `Hostname` (Any)
  - `Whoami` (Any)
  - `LsLocal` (Local, output `notes.txt`)
  - `LsLegacy` (legacy01, `ls`, alias `ls /opt/legacy`, output `inventory-sync.conf  logs/`, with the binary absent)
  - `Disconnect` (legacy01, aliases `exit`, `logout`)
- **`ConnectLegacy`** (Local, `connect legacy01`, alias `ssh legacy01`): RevealedBy `Mail/Dan_Legacy01Access`, SourceLabel "Dan's email".
- **Revealed by `Wiki/ServerTroubleshooting`** (SourceLabel "Server Troubleshooting"):
  - `Uptime` (legacy01): output `up 3652 days, 4 hours`
  - `Ps` (legacy01, `ps aux`, aliases `ps`, `services`): output lists PID 1042 `inventory-sync`. Reveals `Inspect` and `Curl`. ReachesTag `Incident.Legacy01.ProcessesSeen`.
- **Revealed by `Ps`** (SourceLabel "ps aux output"):
  - `Inspect` (legacy01, `inspect 1042`, alias `ls -l /proc/1042/exe`): output `/proc/1042/exe -> /opt/legacy/inventory-sync (deleted)`
  - `Curl` (legacy01, `curl localhost:8080`, alias `test inventory-sync`): output `HTTP/1.1 200 OK  inventory-sync v2.3`

**Rows in `DT_TerminalHosts`:**
- `legacy01`: Password, password `Sync2016`, ArrivalTag `Incident.Legacy01.Start`, UnlockTag `Incident.Legacy01.Connected`, banner `legacy01 — inventory host. Authorized personnel only.`
- `cache-01`, `cache-02`, `dns-01`, `dns-02`: Denied.

**New row in `DT_Mails`, `Dan_Legacy01Access`** (placeholder):
- From Dan, to Dan's own inbox (a note to self).
- Subject "legacy01 console access", with an old date and a low SortOrder.
- The body says the server room console reaches legacy01 with `connect legacy01` and gives the password `Sync2016`.
- Availability `ListedComputers` = `Computer.Dan`, ArrivalTag `Incident.Legacy01.Start`.

- [ ] **Step 1: Create both tables and add the rows** via unreal-mcp, then save only these three asset paths.
- [ ] **Step 2: Verify:** read the rows back via MCP. Check the 12 command rows and 5 host rows, and that the `Dan_Legacy01Access` row exists with the right Availability.
- [ ] **Step 3: Commit** `Content/Features/Computers/DT_TerminalCommands.uasset`, `Content/Features/Computers/DT_TerminalHosts.uasset` and `Content/Features/Computers/DT_Mails.uasset` with `feat: terminal command and host data, Dan's legacy01 mail`. `DT_Mails` already has uncommitted user changes, so **ask the user before staging it**.

### Task 6: AC_TerminalOs, WBP_TerminalScreen, BP_TerminalComputer in the server room

**Files:**
- Create: `/Game/Features/Computers/Terminal/AC_TerminalOs` (BP child of `UTerminalOsComponent`, with `Commands` and `Hosts` set to the Task 5 tables)
- Create: `/Game/Ui/Computer/Terminal/WBP_TerminalScreen` (parent `UTerminalScreenWidgetBase`), `/Game/Ui/Computer/Terminal/WBP_TerminalNotebookEntry` (parent `UTerminalNotebookEntryWidget`)
- Create: `/Game/World/Components/BP_TerminalComputer`
- Modify: `/Game/Maps/MainOffice` (place one instance in the server room)

- [ ] **Step 1: Inspect `BP_ComputerScreen` via MCP** and write down in the task report:
  - how it shows `WBP_OSRoot` (widget component or another path);
  - how the player enters and leaves the screen and gets input;
  - every graph node that references `UOperatingSystemComponent`.
  Also locate the server room in `MainOffice` (behind `BP_AccessCardReader`).
- [ ] **Step 2: Build `BP_TerminalComputer`** with the same mesh and the same enter/leave interaction, but no `UOperatingSystemComponent`. Add `AC_TerminalOs`.
  - The screen shows `WBP_TerminalScreen`.
  - On enter, call `AC_TerminalOs.Boot()`, then `WBP_TerminalScreen.BindTerminal(AC_TerminalOs)`.
  - Duplicating vs subclassing is your call from Step 1. Duplicating is safer if the parent graph assumes the OS component.
- [ ] **Step 3: Lay out `WBP_TerminalScreen`:**
  - The bound widgets from Task 4, full-screen.
  - The transcript plus prompt and input take about 70% of the width on the left; `NotebookList` takes about 30% on the right, under a "NOTEBOOK" header.
  - Use the colors and monospace font from Global Constraints.
  - Set `EntryClass` = `WBP_TerminalNotebookEntry`.
- [ ] **Step 4: Place one `BP_TerminalComputer` in the server room** and save only the asset paths above.
- [ ] **Step 5: Playtest in PIE** and check each item:
  1. Walking up and using the console shows the banner and `amino@srv-console:~$ `.
  2. The notebook shows only Basics.
  3. Typing `connect legacy01` gives `Host not found: legacy01.`
  4. `Investigation.AddTag Incident.Legacy01.Start`, then read Dan's mail on Dan's station. Back at the console, `connect legacy01` is in the notebook marked new.
  5. Clicking it types itself, then prompts `Password:` with masked input.
  6. A wrong password gives `Access denied.`; `sync2016` connects and shows the banner.
  7. Read Server Troubleshooting, then click `ps aux`: `inspect 1042` and `curl localhost:8080` appear marked new.
  8. Clicking `inspect 1042` shows `(deleted)`.
  9. Pressing a key during the typing animation skips it.
  10. Leaving and coming back resets the screen. `connect legacy01` then connects with no password.
  11. No Binux station shows a terminal app.
- [ ] **Step 6: Commit** the new assets plus `Content/Maps/MainOffice.umap` with `feat: server room terminal computer`. `MainOffice.umap` already has uncommitted user changes, so **ask the user before staging it**.
