# Modular Desktop UI

A C++ application base supplies shared window behavior. Each app owns its specific content and logic. The window manager uses UDesktopApplication and data assets, with no knowledge of Email or Notes.

## Try the desktop

Open `/Game/Ui/DesktopSystem/Demo/L_DesktopFrameworkDemo` and Play. Email and Notes open as separate windows. Drag a title bar, click either window to bring it forward, drag the lower-right grip to resize, and use the window controls to minimize or close. Taskbar items restore windows. The header launcher and desktop buttons open registered apps.

Escape exits the desktop. F10 reopens the demo desktop. After exiting, the demo pawn can move; point at a computer and press E to open that computer's profile. The second computer exposes Notes only. Current project maps and default game mode are unchanged.

The About app demonstrates adding a third app entirely through a Widget Blueprint, definition and profile registration. Its definition allows multiple instances; Email and Notes are single-instance.

## Add a Blueprint application

1. Create a Widget Blueprint with parent `DesktopApplication`. Give it a name such as `WBP_CalendarApp`.
2. Build its own Designer layout. The C++ parent has no Designer hierarchy to constrain the app.
3. Implement `Event On Application Opened` for initialization. Its context provides `Computer Id` and `Data Provider`.
4. Implement only the app's domain behavior. Use inherited `Request Close`, `Request Focus`, `Request Minimize`, `Request Restore`, `Request Move` or `Request Resize` when the app needs these operations.
5. Create a Data Asset of type `DesktopApplicationDefinition`. Set `AppId`, `Title`, optional `Icon`, `ContentWidgetClass`, and `WindowConfig`.
6. Add the definition to a `DesktopComputerProfile.Applications` array. That is registration.
7. Call `Open Application` on the manager with the ID, or use the automatically generated launcher/desktop button.

No frame duplication, app-specific manager changes, concrete casts in the manager, or drag graphs are needed. For a native app, derive from UDesktopApplication and override the same lifecycle events; keep its code in its own application header/source files.

## Blueprint lifecycle nodes

```text
Event On Application Opened(Context)
  -> Get Context.DataProvider
  -> Resolve the app's provider contract
  -> Bind Event to provider's change dispatcher
  -> Populate the app's own widgets

Event On Application Activated / Deactivated
  -> Optional app-specific response to activation

Event On Application Closing
  -> Unbind this app's provider subscriptions
  -> Save domain data if the app owns it

Event On Application Closed
  -> Optional completion notification
```

When overriding an inherited native app such as DesktopNotesApplication, call the parent lifecycle implementation to keep that native app's data bindings. A new direct DesktopApplication subclass has empty default hooks.

`OnApplicationOpened` is the app lifecycle entry; do not use Widget Construct as a once-only initialization signal. Reentrant requests are queued while a manager transition is running. A queued OpenApplication returns null immediately; observe OnWindowsChanged or query GetWindows after the transition rather than treating that return as a completed launch.

## Open a session from gameplay

Add a `DesktopSessionComponent` to the local PlayerController. The new `DesktopComputer.Interact(PlayerController)` can also create the component if absent.

```text
Your computer interaction event
  -> Get owning/local PlayerController
  -> Get DesktopSessionComponent
  -> Open Desktop(Profile, optional DataProvider)
  -> Get Window Manager
  -> Open Application(AppId)
```

The component owns one desktop session. A profile selects the permitted app definitions, desktop/frame skins, computer ID and optional provider class. Pass an existing gameplay provider explicitly when state already lives elsewhere.

Closing a window creates a new app widget on the next launch. Minimizing keeps the same widget. Persistent domain data belongs in a provider, not the window widget or definition asset. The demo provider retains notes and mail read state per ComputerId in memory while the owning session component survives. Disk SaveGame persistence is an extension point.

The component enables the cursor, suppresses movement/look using balanced input-ignore calls, and selects UI input mode. Escape closes the session and restores GameOnly by default. If your game uses another input policy, set `bRestoreGameOnlyInput=false` and restore the policy in `OnDesktopClosed`. Cursor visibility and prior focus are restored separately.

## Responsibilities and class contracts

| Class | Purpose |
| --- | --- |
| UDesktopApplication | Common app API, lifecycle hooks, composed frame and shared pointer gestures |
| UDesktopWindowManager | Registry, instance IDs, state transitions, focus, stacking and teardown |
| UDesktopWindowFrame | Shared UMG skin, controls and Named Slot |
| UDesktopPointerHandle | Mouse capture for title dragging and corner resizing |
| UDesktopWidget | Registry-driven launcher, desktop buttons, taskbar and window canvas |
| UDesktopWorkAreaCanvas | Reports actual layout geometry changes without polling Tick |
| UDesktopSessionComponent | Session lifetime, owning player, input and per-computer provider retention |
| UDesktopApplicationDefinition | Immutable app metadata, widget class and window capabilities |
| UDesktopComputerProfile | Available applications and computer context configuration |
| UDesktopContext | ComputerId and explicit provider passed to each app |
| DesktopEmailApplication / DesktopNotesApplication | Separate example-specific data binding, behavior and layouts |

Public window handles are FGuid instance IDs. Definitions use FName app IDs. A single-instance launch restores/focuses an existing window. Multi-instance apps get new handles. Registry validation rejects empty/duplicate IDs, abstract/missing content classes and invalid sizes.

## Customize UMG appearance

`/DesktopUI/Framework/WBP_Desktop` and `WBP_WindowFrame` contain editable Designer trees generated from the native fallback layouts. Apps do not inherit those visual trees: the base creates a frame and inserts application content into `ApplicationContent` at runtime.

Keep these frame widget names when editing its skin: `ApplicationContent` (Named Slot), `DragRegion` (DesktopPointerHandle), `CloseButton`, and optionally `MinimizeButton`, `ResizeRegion`, `TitleBackground`. The title and icon live inside the drag region's tree. The desktop requires `WindowCanvas`; use DesktopWorkAreaCanvas to receive all geometry changes, including DPI/layout changes. `LauncherItems`, `DesktopIcons`, `TaskbarItems`, `ComputerLabel` and `ExitButton` are optional named presentation widgets.

Canvas frame slots use top-left anchors, zero alignment, explicit local position/size and bounded sequential ZOrder. Pointer screen positions are converted with the work area's AbsoluteToLocal. Do not additionally divide by DPI or move frames using render transforms. Only title/resize regions capture the mouse; preview click-to-focus returns Unhandled so text inputs and buttons keep working.

Minimize, close and session exit cancel any active gesture. Mouse capture loss also ends dragging. Bounds are re-clamped whenever work-area geometry changes. Very small work areas can temporarily reduce windows below their configured minimum so their controls remain reachable.

## Source and asset layout

```text
Plugins/DesktopUI/Source/DesktopUI/Public/          Shared Blueprint-friendly contracts
Plugins/DesktopUI/Source/DesktopUI/Private/         Shared implementation
Plugins/DesktopUI/Source/DesktopUI/{Public,Private}/Demo/  Example app files
Plugins/DesktopUI/Source/DesktopUIEditor/           Asset generation and engine tests
Plugins/DesktopUI/Tests/                            Portable state-machine tests
/DesktopUI/Framework/                               Editable shared UMG skins
/Game/Ui/DesktopSystem/Applications/                 Independent app Widget Blueprints
/Game/Ui/DesktopSystem/Definitions/                  Application definition assets
/Game/Ui/DesktopSystem/Profiles/                     Computer profiles
/Game/Ui/DesktopSystem/Demo/                         Isolated demo map
```

## Build and verify

Build the project's editor target with UnrealBuildTool after changing C++ source. Structural changes to reflected classes may require restarting the editor. The plugin has a runtime module and a separate editor-only module; runtime use does not require the editor generator.

Engine automation group: `DesktopUI` (computer-data isolation and manager lifecycle/reentrant launch). The portable `Tests/WindowModelTests.cpp` exercises the same state model used by the runtime manager. Real pointer capture, text editing, stacking visuals and DPI behavior also require live PIE checks.

`DesktopUIEditorLibrary.CreateDemoAssets` generates demo assets and `ValidateDemoAssets` recompiles/checks the five demo Widget Blueprints. Run generation in a temporary host: it creates a new demo map and should not be used to change the level currently being edited in a working project. Existing assets are retained when present.

## Extensions

Add disk persistence, unsaved-change confirmation, maximize/snap, async app loading, controller navigation, CommonUI integration, or world-space interaction behind these contracts. CommonUI may manage surrounding menus; it does not replace free-floating window management.
