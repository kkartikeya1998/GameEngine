# game-state-ui

Folders: `games/pokemon_rpg/include/pokemon_rpg/state`, `games/pokemon_rpg/src/state`, `games/pokemon_rpg/include/pokemon_rpg/ui`, `games/pokemon_rpg/src/ui`. Layers `state` and `ui`: may include
every layer up to `session`, and each other.

## 1. Overview

The screens on the engine's state stack and the menu helpers they draw with. `GameplayState` owns the
`GameSession`, ticks it and has its `GameplayRenderer` draw the world. Right above it is always one state with the player's controls and menus, which turns keys into a `GameplayIntent`:
`ExplorationState` (D199), or while a battle runs `BattleState`, with the battle's HUD too; the world goes on below (D179). Overlays (`PauseState`,
`InventoryState`, `TeamState`, `DialogueState`) are pushed on top; they get a `UiContext` and the services they use (`InventoryService&`),
never the `GameContext` (D196) nor the `Registry`. States are built only through `StateFactory`. `StateStackPresenter` implements the
domain's `IInteractionPresenter` port by pushing dialogue states, and `IEvolutionPresenter` by pushing the dialogues and
`EvolutionState` around an evolution ([game-progression](game-progression.md)).

## 2. Important types

| Type | Role |
|---|---|
| `GameplayState` | The bottom of the stack: hosts the world, and steers nobody. Owns the Debug keys (`debug_`, a `KeyBindings<GameplayIntent>`), a `GameplayRenderer`, `StateStackPresenter`, `unique_ptr<GameSession>`, `optional<FeedbackPopups>` and `optional<LevelUpNotice>` (made in `onEnter`, the last two after the session; reset in `onExit`, the session last), and a `CameraShake`, which it feeds from `CombatantDamaged` and advances by the frame dt, also in `updateBlocked` (D191), which lets the effects and popups play out (`GameSession::tickUnderOverlay`) unless the overlay stills them (D199). Each update advances the notice by the frame dt, ticks the session, and renders by `renderer_.render(renderSystem, session, font_, levelUp_->shown(), shake_.offset())`. `onEnter` pushes `ExplorationState`, entered in the same update. `followMode`, before and after the tick, asks `battles().isRunning()` and, if the state in control (`control_`) doesn't match, replaces it where it stands by the other one (`StateMachine::replace(which, state)`, never a pop or a push: a loss has just pushed its dialogue, which stays on top) (D182, D199). `session()`: for tests. Debug F7 grants the player `ProgressionService::toNextLevel` (E05), F8 teaches it four of the newer moves (`kDebugMoves`) (`GameSession::teachPlayer`), F9 adds a Pokemon to the team at the leader's level (the species with a form, one after the other by id; in a full team in the place of the first who waits), F10 has each of the team lead in turn (`GameSession::changeLeader`; wild_pokemon WP07). |
| `ExplorationState` | The player's side of the world outside a battle (state_cleanup SC05, D199): polls `makeExploration()`, opens Pause and Inventory (`PlayerMenus`) or the team's screen (T, wild_pokemon WP11; not if a battle has just begun) or else steers by the session's `PlayerInput`, a throw press (P) aimed by `mouseAim` (wild_pokemon WP08). It is given a `UiContext`, the assets, a `const GameSession&` (for the player's id), the `PlayerInput&`, the `InventoryService&` and a function that makes the `TeamState`, so it can't change the team itself. `blocksUpdateBelow()` and `stillsBelow()` are as `BattleState`'s. It draws nothing: the player's HUD is seen in a battle too, so it is `GameplayRenderer`'s. |
| `BattleState` | The player's side of a battle (battle_state BS05, D179): polls `makeBattle()`, opens Pause and Inventory (`PlayerMenus`), sets the aim of an attack press and of a throw press (P) by `mouseAim` (`MouseAim.h`): `windowToWorld(mouse, window size, session.cameraView())`, the view the last frame was drawn with (one frame of camera lag, B10) but without its shake (D191), and steers by the session's `PlayerInput`. It is given a `const GameSession&`, the `PlayerInput&`, the `InventoryService&`, a `UiContext`, the assets, the events and the config, so it can't tick the session or change its world (state_cleanup SC02, D197). `blocksUpdateBelow()` and `stillsBelow()` are true only in a frame in which it opened a menu, so the world and its effects stop at once. It is made with `GameplayState`'s font and owns a `BattleHudRenderer` and the `SendOutNotice`, which it advances by the frame dt, but not in a frame in which it opened a menu, as the world stands still then; `render` draws the battle's HUD with both (BS06). |
| `GameplayRenderer` | Draws one gameplay frame (R12): `render(renderSystem, const GameSession&, font, levelUp = nullopt, shake = {})` → the `CameraView` it used: the session's, moved by `shake` but not past the map's edge (D191). Holds only references (`ResourceCache&`, `const AssetDatabase&`, `const GameConfig&`, from `GameContext`), no state. In order: the camera view, the culled tiles (`MapRenderer`), the shadows (`ShadowRenderer`), every sprite but a faint's picture in the hidden part of a blink (`FaintEffect::isHidden`, D176; `ShadowRenderer` leaves its shadow out too) (bottom-centred at its position raised by its `ElevationComponent::z` (a dropped item by its `DropBounceComponent::z`, D195; a thrown ball by its `ThrownBallComponent::z`, and turned by its `rotation` around the middle of its picture, wild_pokemon WP08), plus `SpriteFrameComponent::offset` × render scale, the clip's pivot, H02; its depth `spriteDepth(asset, pos)`, or with an elevation `spriteDepth(asset, pos, floor)` = max(that, `floor.depth + kFloorDepthStep`), so it draws in front of the box it is over or stands on, H04; with its `SpriteFlashComponent::white` as `flash`, E07; one that was just caught all red, smaller and nearer to the ball by `CatchEffect::poseOf`, D228; with an `EffectPoseComponent` raised by its z, stretched, turned and mirrored around that point, D160, D165, and only its rows above or below a line for one half of a ring, D167; Debug: its collider's footprint, at the position, and, when the box has a height, its top: the footprint raised by the top), a wave without art (`WaveRenderer`), in Debug the hit boxes of the moves (`MoveHitBoxRenderer`), entity text (only with a valid font; a centred one measured with `RenderSystem::textWidth`; its shadow, just before it at the same depth, or its border, 1 px, dark and as transparent as the text; EI04), `PlayerHudRenderer` (section 5.2). What a battle adds is `BattleHudRenderer`'s. |
| `BattleHudRenderer` | Draws what is seen of the running battle beside its world (battle_state BS06): `render(renderSystem, const GameSession&, font, sentOut = nullopt)`, called by `BattleState::render`, so after `GameplayRenderer` in the same frame. Holds only references (`const AssetDatabase&`, `const InputManager&`, `const GameConfig&`), no state. In order: `BattleAreaRenderer`, `HealthBarRenderer`, `AimMarkerRenderer` (the mouse through `RenderSystem::cameraView()`, the view this frame is drawn with, shaken or not, D191), `OpponentListRenderer`, `PlayerHudRenderer::submitTeam` (wild_pokemon WP12), `SendOutNoticeRenderer`, `BattleFadeRenderer`. In the Intro of a battle with a venue the health bars, the aim marker, the list and the team wait until its field is there (trainer_battle T06b, D152). Nothing at all without a battle, as `BattleState` may be a frame behind (D182). |
| `CameraShake` | The shake of the picture when the player is hit (D191): `hit(share)`, `update(dt)`, `strength()` and `offset()`, in whole world px. A sine that dies away, by `GameConfig::cameraShake`; a new hit starts it again and never makes it weaker. Knows no session and no events: `GameplayState` feeds it. |
| `FeedbackPopups` | The popups and markers of gameplay facts (R13). Its constructor `(EventBus&, GameSession&, const AssetDatabase&, const HealthBarConfig&)` subscribes, in an `engine::SubscriptionSet` (its last member), to `CombatantDamaged` → `session.popUp` of the number and of the line that `DamagePopup::of` gives, each if it isn't empty (B08, EI04): just above the target's health bar (`CombatantDamaged::head` and `barRects`), the number above its line; and `session.showHit(used, middle)` (the move's hit effect), `MoveHadNoEffect` → "No effect" in the same place (both by `popUpHit`), without the hit effect (EI05, D193), `ExperienceGained` → "+N Exp", light blue (E05), `ItemGranted` → "+N Potion", pale yellow, picked up or given by a script (battle_state BS07, D188), `ThrowRefused` → "No Pokeballs left" or "Your team is full", white, over the thrower (wild_pokemon WP08), `PokemonCaught` → "Caught Mareep!", pale yellow, over where its head was (WP09), and `Alerted` → `session.mark` of a yellow "!" (`FloatingTextSystem::kMarkerCharacterSize`) over the entity's head (`headHeight` + 4 px), held, not rising or fading, for the event's seconds; it follows the head up a jump (`FloatingTextComponent::followsHeight`), while the popups follow the owner's ground position. Holds the session by reference; `GameplayState` makes it after the session and destroys it before. Not copyable or movable. |
| `LevelUpNotice` | The HUD's level-up line. `(EventBus&, const GameSession&)` subscribes to `LeveledUp`; one of the session's player (at delivery) starts the notice again for that level. `update(dt)` (from `GameplayState::update`, so it waits under an overlay); `shown()` → `optional<PlayerHudRenderer::Notice>{level, progress 0..1}` for `kSeconds` (1.5). Another entity's level up shows nothing, and the notice ends when another of the team leads (`PartyChanged`). Not copyable or movable. |
| `SendOutNotice` | The line at the next Pokemon of a led team (trainer_battle T06b) or of the player's (wild_pokemon WP12); `BattleState` owns it, so it goes with the battle. `(EventBus&, const AssetDatabase&)` subscribes to `OpponentSentOut` and `PlayerSentOut`; `update(dt)` from `BattleState::update`, so it waits under an overlay; `shown()` → `optional<SendOutNoticeRenderer::Notice>{lines, progress 0..1}` for `kSeconds` (2). Those sent out at once have a line each, a later one replaces them. Not copyable or movable. |
| `DamagePopup` | `of(HitFacts{amount, effectiveness})` → `HitPopup` (number, line below, colour, the number's size, edge). It starts as the plain number (`-12`, white, 16 px), and each decorator of `kDecorators`, a function from a popup to a popup, adds what it knows (D192): `withEffectiveness` (22 px, gold, "Super effective!"; 13 px, dull blue, "Not very effective"), `withBorder` (a 1 px border in place of the shadow), `withImmunity` (no number, "No effect", grey; last, as it clears). Pure. |
| `MapRenderer` | `submitTiles(renderSystem, resources, map, range)`: draws the tiles of each layer, one texture lookup per layer, z = the layer's number. |
| `HealthBarRenderer` | `submit(renderSystem, registry, battle.healthBar)`: for each `CombatantComponent + HealthComponent + HealthBarComponent + PositionComponent`, an outline, the background box (a full bar, max HP) and a fill `shown · width` wide on `ForegroundEffects` (z = y), centred `margin` above the bar's anchor over the position raised by its `ElevationComponent::z` (H04), but never past the map's top edge (`submit`, D232; `FeedbackPopups` keeps a hit's texts on the map too). Pure parts: `headHeight` (in `ecs/graphics/HeadHeight.h`, with `drawnHeadHeight`, which adds the z; the `HealthBarAnchorComponent` offset × render scale, else the frame's top: (frame height − offset y) × render scale, H02), `fillColor` (high > 50 %, mid > 20 %, low otherwise) and `barRects` (B07). The look comes from `game.json` through `GameConfig`. |
| `EvolutionState` | The evolution screen (E09): an overlay that blocks updates and lets the world render. `onEnter` starts an `EvolutionAnimation`; each `update` polls `defaultBindings()` (Escape and C → `CancelEvolutionCommand`, Press, rebindable; it consumes Escape, so the pause menu doesn't open) and `advance(dt)`; when the animation ends it pops itself and calls `onDone(evolved)` once. Holds the session's `EvolutionService&` through a driver that checks `EvolutionService::token()` before every call. |
| `EvolutionAnimation` | The screen's logic without input: `start` (the old form, facing down, white 0), `update(dt)` follows `EvolutionTimeline` (`setWhite`, `showForm` on each change, `commit` once when done), `requestCancel` before the commit shows the old form and fades the white from its value to 0 over `fadeOut`, then `cancel`. Talks to an `EvolutionAnimation::Driver` (tests use a fake). |
| `GameplayIntent` | One frame of player requests: `control` (an `ActorIntentComponent`, passed to `PlayerInput::steer`; an attack press's `aim` is filled by `BattleState` from the mouse through the last frame's view, only when there is a press, actor_state M03b), `openPause`, `openInventory`, `cycleDebugMap`, `debugLevelUp`, `debugTeachMoves` (Debug only). |
| `ShadowRenderer` | `submit(renderSystem, registry, assets, config.shadow, jump height in world px)` (H04, D87): if `game.json` names a shadow, for each `ElevationComponent + PositionComponent` that frame of its sheet, centred on the collider's footprint (a point at the position without one; the picture of a faint or a catch keeps the footprint of who it shows, D176, and that of a catch shrinks with it, D228) raised to `floor.z`, as wide as the footprint (the frame's own size without a collider) times `shrink(z − floor.z, jumpHeight)` = 1 − ½·clamp(h / jumpHeight, 0, 1): half size at the jump's height and above. On the map's ground (floor depth −inf) on `GroundDecoration` at the footprint's centre y, under every character; on a top on `Characters` at `floor.depth + kFloorDepthStep/2`, in front of the box and behind its entity. `place` is the pure part. An item that bounces (`DropBounceComponent`) and a thrown ball (`ThrownBallComponent`) have one too, on the ground at the foot of its picture and as wide (D195). |
| `BattleAreaRenderer` | `submit(renderSystem, area, view, battle.areaLook)` (group_battle G08, D140), with `session.battles().area()`, so only during a battle: up to three parts, rings for a circle, rects for a rectangle (`frame(outer, inner)`: the four around the inner one; G09). The `fill` and the `line` along the inside of the edge on `GroundDecoration` (z −1: under the shadows), and the `outside`, from the edge to the view's end (a circle's: `coveringRadius(area, view)`), on `ForegroundEffects` (z −1: over the creatures, under the bars and the marker). A transparent colour isn't submitted. Look from `game.json` `battleArea`. |
| `WaveRenderer` | `submit(renderSystem, registry)`: every `WaveComponent` without a sprite (its move has no `effects.travel`) as a translucent blue box on `Projectiles`, upright around its turned footprint. |
| `MoveHitBoxRenderer` | `submit(renderSystem, registry)`, called in Debug builds only: the box every move under way hits with, as an exact magenta line on `ForegroundEffects`, its footprint at the bottom and at the top of its span. A projectile's cube; a wave's turned footprint and height, a burst's ellipse (one that is `groundOnly` at the bottom only) and a cone's triangle (these dotted, as `submitRect` draws no slanting line), and the collider of a dasher in `DashPhase::Out` up to its reach. |
| `AimMarkerRenderer` | `submit(renderSystem, registry, player, aim, battle.aimMarker)`: while the player has a `CombatantComponent`, one rect `markerRect(aim, config)` (the configured size, centred on the aim) in the configured colour on `ForegroundEffects` (z = aim y); nothing otherwise. `BattleHudRenderer` passes the mouse through this frame's view, so the marker stays under the cursor (B10, D59). The aim is a point on the ground plane and the move starts from its user's ground position, so the marker has no origin to raise with z (H04). The look comes from `game.json` through `GameConfig`. |
| `PlayerHudRenderer` | `submit(renderSystem, registry, assets, player, font, playerHud, healthBar, notice)`: while the player has a `CreatureComponent`, at the bottom left in screen space on `ScreenOverlay` (z 0, so an overlay's dim covers it): the exp bar, `gap` above it the HP bar (group_battle G06, D134: the real HP without easing, `HealthBarSystem::targetOf`, in `HealthBarRenderer::fillColor`'s colours), each a `HudBar`, and, if the font is valid, `label(species name, level)` ("Squirtle  Lv. 5") `gap` above the HP bar, and with a `Notice` (from `LevelUpNotice`) "Lv. N!" one line above the label (`noticePosition`: risen by `kNoticeRise` = 12 px at the end), gold, fading over the second half (`noticeColor`). Pure parts: `expFraction(growth, level, exp)` (the way from `Experience::at(level)` to `at(level + 1)`, 0..1, 1 at level 100), `label` and `layout(viewport, hpFraction, expFraction, config)` (E06). `submitTeam(renderSystem, font, able, size, config)` draws "Team 2/3" right of the bars, for a team of more than one; only in a battle, by `BattleHudRenderer` (wild_pokemon WP12). The look comes from `game.json` `playerHud` through `GameConfig`. |
| `OpponentListRenderer` | `submit(renderSystem, registry, assets, session.battles().opponents(), font, config)` (group_battle G07, D134): at the bottom right in screen space on `ScreenOverlay`, one entry per opponent of the running battle in joining order, the last at the bottom, so the others stay where they are when the first one leaves: `PlayerHudRenderer::label` and under it a `HudBar` with the real HP (no easing). One in reserve is drawn at `waitingAlpha` times the opacity (`faded`). Nothing without a battle; only the bars without a font; one destroyed since the last step is left out. Pure parts: `layout(viewport, hpFractions, borderWidth, config)`, `faded`. Sizes from `game.json` `opponentList`, the outline and the colours from `playerHud`, the fills from `healthBar`. |
| `SendOutNoticeRenderer` | `submit(renderSystem, font, notice, playerHud)` (trainer_battle T06b): the notice's lines (`text`: "Charmander joins in!", `ownText`: "Go, Mareep!"), top centre in screen space on `ScreenOverlay` (z 0), one under the other, in the size, colour and margins of `playerHud`, fading over the second half. Nothing without a font. Pure parts: `text`, `ownText`, `position(viewport, width, line, config)`, `color`. |
| `BattleFadeRenderer` | `submit(renderSystem, phase, progress)` (trainer_battle T06b, D152): in a battle's `Intro` and `Outro` one black rect over the screen on `ScreenOverlay`, z 0.5: over the HUD (0), under the panels of a menu (from 1). `opacity(phase, progress)` is the pure part: up to black at 0.4, down again from 0.6. Nothing when clear. |
| `HudBar` | A bar of the HUD in screen px (group_battle G06): `at(topLeft, size, borderWidth, fraction)` gives its outline, background and fill; `submit(renderSystem, colours)` draws them on `ScreenOverlay`. |
| `GameplayBindings::makeExploration()`, `makeBattle()`, `makeDebug()` | Both of the first: WASD/arrows move, LShift sprints, Space jumps, P throws a ball (`ThrowBallCommand`, Press, wild_pokemon WP08), Escape pauses, I opens the inventory. Only exploration: E or a left click interacts, T opens the team's screen (`OpenTeamCommand`, wild_pokemon WP11). Only battle: left click, right click, E and Q use move slots 0–3 (`AttackCommand`, Press), 1–6 switch to that one of the team (`SwitchPokemonCommand`, Press, D233). Debug, empty in Release: F5 cycles the scenes `route_1` and `viridian_forest` and F7 levels the player up (`DebugLevelUpCommand`), F8 gives it four of the newer moves (`DebugTeachMovesCommand`), F9 adds a Pokemon to the team (`DebugAddPokemonCommand`), F10 has the next one lead (`DebugNextLeaderCommand`). The F6 debug battle (B07) was removed in B12: content starts battles. |
| `MoveCommand`, `SprintCommand`, `JumpCommand`, `InteractCommand`, `AttackCommand(slot)` (sets `attack = AttackRequest{slot, {}}`; `SprintCommand`, `JumpCommand`, `InteractCommand` set `sprint`, `jump`, `interact`), `OpenPauseCommand`, `OpenInventoryCommand`, `CycleDebugMapCommand`, `DebugLevelUpCommand` | `ICommand<GameplayIntent>`: each sets one field. |
| `PauseState` | Dims the screen and shows Continue / Quit. Escape or Continue pops it; Quit calls `InputManager::requestQuit`. |
| `InventoryState` | Lists the player's stacks (`InventoryService::stacks`, names from `ItemMetadata`) plus Close. Confirm on an item calls `InventoryService::use` and refreshes the list. Escape or I closes it. |
| `TeamState` | The player's team (wild_pokemon WP11, D215, D230): a row for each with its picture (`SpeciesPicture`), name, level, HP bar and HP, the leader first. `Mode`: `Team` (Up and Down choose), `Actions` (Make leader, Move, Release, Back; none for the leader), `Moving` (Up and Down move it, Enter leaves it, Escape puts it back), `Releasing` (No or Yes). It is given the `PartyService&` (`leader`, `others`, `move`, `release`) and `GameSession::changeLeader` as a function, whose `LeadError` it shows as a line. Escape and T go one step back, from `Team` out. |
| `SpeciesPicture` | `of(content, assets, species, feet, maxHeight)`: the first frame of a species' form (`SessionContent::forms`), looking down, as a `ResolvedSprite` for `RenderSystem::submit` in screen space. The feet are where the form's `sortOffset` says. |
| `DialogueState` | One text box at the bottom of the screen (its text wrapped to the box, `UISystem`). Enter, E, a left click or Escape calls `finish()`: pop itself, then run `onDone` once. `text()` (tests). |
| `ChoiceState` | The question in the dialogue box, the options in a list above its right end. Up/Down move the cursor (wrapping), Enter or E picks, Escape picks the last option. `handle(MenuContext)` is one frame's input; `choose(index)` pops itself, then runs `onChosen` once. |
| `UiContext` | What every overlay needs (state_cleanup SC01, D196): the input, the state stack, the resource cache and the UI font's path, as references; made from a `GameContext` by `uiContextOf`. `font()` asks the cache, which loads the font at the first call. |
| `PlayerMenus` | `open(intent, ui, assets, inventory, player)`: pushes the pause menu or else the inventory, if the intent asks for one, and says whether it did. `ExplorationState` and `BattleState` both call it (state_cleanup SC02). |
| `StateStackPresenter` | `(UiContext, const EvolutionConfig&)`. `showDialogue` → `push(makeDialogue(text, onDone))`; `showChoice` → `push(makeChoice(text, labels, onChosen))`; `showEvolution` (`IEvolutionPresenter`, E08/E09): dialogue "What? <Name> is evolving!" → `EvolutionState` → "Congratulations! Your <Name> evolved into <Into>!" or "Huh? <Name> stopped evolving!", then `onDone(evolved)`; no battle method: `GameplayState` puts `BattleState` in control by itself (D182), and `startBattle` was removed in B06. |
| `StateFactory` | `makeGameplay(ctx)`; `makeExploration(ctx, session)` and `makeBattle(ctx, session, font)`, which hand their state only the parts of both that it uses; the overlays take a `UiContext`: `makePause(ui)`, `makeInventory(ui, assets, inventory, player)`, `makeTeam(ctx, session)`, `makeDialogue(ui, text, onDone)`, `makeChoice(ui, text, labels, onChosen)`, `makeEvolution(ui, timing, evolution, view, onDone)` (E09). |
| `MenuInput` | `bindDefaults` (Up/Down/Enter/Escape) and `bindBackKey` for `KeyBindings<MenuContext>`. |
| `MenuContext`, `NavigateUpCommand`, `NavigateDownCommand`, `ConfirmCommand`, `CancelCommand` | Menu intent and the commands that set it. |
| `Panel<Ctx>`, `MenuOption<Ctx>` | A titled option list with a cursor; each option holds an `ICommand<Ctx>`. |
| `UISystem` | `handleNavigation` (wrapping cursor, run the selected command on confirm), `handleDefaultBack` (cancel pops), `render` for a `Panel` and for a `DialogueBoxData` (its text wrapped by words to the box's width, `TextWrap::lines` measured with `RenderSystem::textWidth`). |
| `TextWrap::lines(text, maxWidth, measure)` | Pure, greedy word wrap: as many words per line as fit, `\n` starts a line, a word wider than the line gets its own. |
| `UILayout`, `UILayoutResolver` | Anchor + size (fixed pixels or a fraction of the viewport) + offset, resolved against `RenderSystem::viewportSize()`. |
| `DialogueBoxData` | Speaker (unused today), text and layout. |
| `UIType` | Classifies a panel (`NonDiegetic`, ...); stored, not read. |

## 3. Class relationships

```mermaid
classDiagram
    class IGameState {
        <<interface>>
        +onEnter()*
        +onExit()*
        +update(FrameTime)*
        +render(RenderSystem, FrameTime)*
        +updateBlocked(FrameTime, bool stilled)
        +blocksUpdateBelow() bool
        +stillsBelow() bool
        +blocksRenderBelow() bool
    }
    class GameplayState {
        -debug_ KeyBindings~GameplayIntent~
        -control_ IGameState_ptr
        -battleControls_ bool
        -renderer_ GameplayRenderer
        -popups_ optional~FeedbackPopups~
        -levelUp_ optional~LevelUpNotice~
        -shake_ CameraShake
        -subs_ SubscriptionSet
        -presenter_ StateStackPresenter
        -session_ unique_ptr~GameSession~
    }
    class ExplorationState {
        -bindings_ KeyBindings~GameplayIntent~
        -openedMenu_ bool
    }
    class BattleState {
        -bindings_ KeyBindings~GameplayIntent~
        -openedMenu_ bool
        -hud_ BattleHudRenderer
        -sentOut_ SendOutNotice
    }
    class PauseState {
        -panel_ Panel~PauseActionContext~
    }
    class InventoryState {
        -inventory_ InventoryService
        -panel_ Panel~InventoryActionContext~
    }
    class TeamState {
        -party_ PartyService
        -changeLeader_ function
        -mode_ Mode
    }
    class DialogueState {
        -box_ DialogueBoxData
        -onDone_ function
        +finish()
    }
    class IInteractionPresenter {
        <<interface>>
    }
    class StateStackPresenter
    class FeedbackPopups {
        -subs_ SubscriptionSet
    }
    class LevelUpNotice {
        +update(float dt)
        +shown() optional~Notice~
        -subs_ SubscriptionSet
    }
    class CameraShake {
        +hit(float share)
        +update(float dt)
        +strength() float
        +offset() Vec2f
    }
    class SendOutNotice {
        +update(float dt)
        +shown() optional~Notice~
        -subs_ SubscriptionSet
    }
    class GameplayRenderer {
        +render(RenderSystem, const GameSession, FontHandle, optional~Notice~, Vec2f) CameraView
    }
    class BattleHudRenderer {
        +render(RenderSystem, const GameSession, FontHandle, optional~Notice~)
    }
    class StateFactory {
        <<namespace>>
    }
    class GameSession
    class InventoryService
    class PartyService
    class PlayerInput
    class PlayerMenus {
        <<namespace>>
    }
    class GameContext
    class UiContext {
        +font() FontHandle
    }
    class Panel~Ctx~ {
        +title string
        +options vector~MenuOption~
        +selectedIndex int
        +layout UILayout
    }
    class UISystem {
        <<namespace>>
    }

    IGameState <|-- GameplayState
    IGameState <|-- ExplorationState
    IGameState <|-- BattleState
    IGameState <|-- PauseState
    IGameState <|-- InventoryState
    IGameState <|-- TeamState
    IGameState <|-- DialogueState
    IInteractionPresenter <|.. StateStackPresenter
    GameplayState "1" *-- "1" StateStackPresenter
    GameplayState "1" *-- "0..1" GameSession
    GameplayState "1" *-- "1" GameplayRenderer
    GameplayState "1" *-- "0..1" FeedbackPopups
    FeedbackPopups --> GameSession : reference, popUp, mark
    GameplayState "1" *-- "0..1" LevelUpNotice
    LevelUpNotice --> GameSession : const reference, player()
    GameplayState "1" *-- "1" CameraShake
    BattleState "1" *-- "1" BattleHudRenderer
    BattleState "1" *-- "1" SendOutNotice
    GameplayRenderer ..> GameSession : reads, per render
    BattleHudRenderer ..> GameSession : reads, per render
    GameSession "1" *-- "1" InventoryService
    GameSession "1" *-- "1" PlayerInput
    InventoryState --> InventoryService : reference, owned by the session below
    GameplayState ..> StateFactory : makeExploration, makeBattle
    ExplorationState ..> PlayerMenus : open
    BattleState ..> PlayerMenus : open
    PlayerMenus ..> StateFactory : makePause, makeInventory
    ExplorationState ..> StateFactory : makeTeam, by a function
    TeamState --> PartyService : reference, owned by the session below
    TeamState --> UiContext : copy
    ExplorationState --> GameSession : const reference, owned by GameplayState below
    ExplorationState --> PlayerInput : reference, steer, owned by the session below
    ExplorationState --> InventoryService : reference, for the inventory menu
    BattleState --> GameSession : const reference, owned by GameplayState below
    BattleState --> PlayerInput : reference, steer, owned by the session below
    BattleState --> InventoryService : reference, for the inventory menu
    StateStackPresenter ..> StateFactory : makeDialogue
    PauseState "1" *-- "1" Panel~Ctx~
    InventoryState "1" *-- "1" Panel~Ctx~
    UISystem ..> Panel~Ctx~ : navigates, renders
    GameplayState --> GameContext : copy
    ExplorationState --> UiContext : copy
    BattleState --> UiContext : copy
    PauseState --> UiContext : copy
    InventoryState --> UiContext : copy
    DialogueState --> UiContext : copy
    StateStackPresenter --> UiContext : copy
```

`GameContext` holds `EngineServices` (references to the engine's services) and references to `PokemonGame`'s
event bus, config, random, content manifest and session content. `GameplayState` keeps a copy. `ExplorationState`, `BattleState` and the overlays keep a
`UiContext`, whose references have the same owners; a callback that runs later holds a copy of it.

## 4. Ownership and lifetime

- The engine's `StateMachine` owns the states. `GameplayState` is the bottom of the stack.
- `presenter_` is declared before `session_`: the session's `InteractionDirector` holds a reference to it.
- `popups_` is declared last and holds `GameSession&`: it is made after `session_` and reset before it (in `onExit`,
  and first on destruction), so a handler never reaches a destroyed session.
- `renderer_` holds references to the engine's `ResourceCache` and `AssetDatabase` and the game's
  `GameConfig`, owned by `Application` and `PokemonGame`, which outlive every state. It gets the session per call. The same
  holds for `BattleState::hud_`, which has the `InputManager` instead of the `ResourceCache`.
- `BattleState` holds a `const GameSession&`, which it reads for the aim and its HUD, and two of the session's parts, the
  `PlayerInput&` and the `InventoryService&` (D197). `ExplorationState` holds the same three. The session is `GameplayState`'s, below them on the stack. `GameplayState::control_` points back at the one that is there; only `followMode` takes it off, or
  the stack's `clear`, which then exits `GameplayState` too.
- `InventoryState` holds `InventoryService&` from the session in the `GameplayState` below it. The overlay is above
  it on the stack, so it is popped (or, at shutdown, exited by `clear`, top to bottom) first. `TeamState` holds the `PartyService&` and calls the session's `changeLeader` for the same reason.
- Fonts are `FontHandle`s from the engine `ResourceCache`, fetched in `onEnter` (gameplay) or asked for at every `render`
  (overlays, `UiContext::font`). The cache loads the font once and owns it.
- Blocking: every state but `ExplorationState` and `BattleState` keeps the default `blocksUpdateBelow() == true` (the session doesn't tick under an overlay; `GameplayState::updateBlocked` calls `GameSession::tickUnderOverlay`, which only lets the effects of moves, the popups and a dropped item's bounce play out, and not under a state whose `stillsBelow()` is true: `PauseState`, `InventoryState`, `TeamState`, and the state in control in the frame it opens one of them, D199)
  and `blocksRenderBelow() == false` (the world stays visible). `DialogueState` states the `false` explicitly.

## 5. Runtime flow

### 5.1 Input to intent

```mermaid
sequenceDiagram
    participant SM as "StateMachine"
    participant B as "ExplorationState or BattleState"
    participant G as "GameplayState"
    participant KB as "KeyBindings#lt;GameplayIntent#gt;"
    participant IM as "InputManager"
    participant S as "GameSession"

    SM->>B: update(frameTime)
    B->>KB: poll(input): its keymap
    KB->>IM: isKeyDown / wasKeyPressed per binding
    KB-->>B: GameplayIntent (each bound command executed on it)
    alt "openPause or openInventory"
        B->>SM: push the menu, and block this frame's updates below
    else "otherwise"
        B->>B: BattleState: intent.control.attack->aim = mouseAim(input, session) (only with an attack press; a throw press the same)
        B->>S: playerInput: steer(intent.control)
        B->>B: BattleState: sentOut_.update(dt)
    end
    Note over G: not if the one above opened a menu
    SM->>G: update(frameTime)
    G->>SM: followMode: replace the state in control if a battle began or ended
    G->>S: requestMapChange(next) (cycleDebugMap, Debug only)
    G->>S: tick(frameTime)
    G->>SM: followMode again
```

Pushes apply at the end of `StateMachine::update`, so the new overlay updates first on the next frame and the key
that opened it can't also close it. A battle that begins as events are delivered is followed an update later, and the
keys of that update are still exploration's; a menu opened in it lands above `ExplorationState`, and `BattleState` and its
HUD come once it is closed. The battle waits meanwhile.

### 5.2 Render

```mermaid
flowchart TD
    A["StateMachine::render: states down to the first that blocks render, drawn bottom first"] --> B["GameplayState::render: renderer_.render(renderSystem, *session_, font_)"]
    B --> C["GameplayRenderer::render: setCameraView(session.cameraView() moved by the shake)"]
    C --> D["Culling::visibleTiles(view, tileSize, width, height): view plus one tile"]
    D --> E["MapRenderer::submitTiles: each layer in order, submitTile for each visible tile that isn't empty"]
    E --> SH["ShadowRenderer::submit: each Elevation + Position, at its floor, GroundDecoration or (on a top) Characters; each item that bounces"]
    SH --> F["each Sprite + Frame + Position: Debug: submitDebugRect for its footprint, and its top if finite; depth = spriteDepth (y plus the sprite's sort offset; with an elevation at least floor.depth + 1), drawn at the position raised by z plus frame.offset × renderScale, flash = the larger of HitFlash::whiteOf and SpriteFlashComponent::white (1 and red for a CaughtComponent), submit(layer, depth, sprite, CenterBottom)"]
    F --> H["each TextRenderComponent + Position: its shadow if it has one, then submitText (world space), with its border if it has one"]
    H --> HUD["PlayerHudRenderer::submit: name, level, HP bar, exp bar and level-up notice, ScreenOverlay, screen space"]
    HUD --> BR["BattleState::render, while it is in control: hud_.render(renderSystem, session_, font_, sentOut_.shown()); nothing without a battle"]
    BR --> BA["BattleAreaRenderer::submit: fill and line on GroundDecoration under the shadows, the outside on ForegroundEffects under the bars"]
    BA --> HB["HealthBarRenderer::submit: each combatant's bar, ForegroundEffects"]
    HB --> AM["AimMarkerRenderer::submit: the marker at the mouse while the player is a combatant"]
    AM --> OL["OpponentListRenderer::submit: name, level and HP bar of each opponent, ScreenOverlay, screen space"]
    OL --> TM["PlayerHudRenderer::submitTeam: how many of the player's team can fight, ScreenOverlay, screen space"]
    TM --> SO["SendOutNoticeRenderer::submit, if one was sent out: top centre, ScreenOverlay, screen space"]
    SO --> FA["BattleFadeRenderer::submit: black over all of it, in the Intro and Outro of a battle with a venue"]
    HUD --> I["overlay render: submitRect / submitText on ScreenOverlay or UI, screen space"]
    FA --> I
```

`GameplayRendererTests` pins the order that reaches the backend, `BattleHudRendererTests` that of a battle's whole frame. What is drawn where doesn't depend on which state submits it: only at an equal pass, layer, z and texture does the order of submission decide. Sprites sort by layer, then z, so an entity lower on the screen draws over one above it. The engine sorts and draws
everything in `RenderSystem::endFrame` ([engine-render](engine-render.md)).

### 5.3 Menus

`PauseState` and `InventoryState` poll a `KeyBindings<MenuContext>`, call `UISystem::handleDefaultBack` (cancel pops
the state), then `UISystem::handleNavigation`, which moves the cursor and on confirm executes the selected option's
command with the state's action context (`PauseActionContext`, `InventoryActionContext`). Item use runs synchronously,
so `InventoryState` rebuilds its options in the same frame. `TeamState` polls the same bindings, but what a confirm does depends on its `Mode`, so its options carry no command.

## 6. Notes and risks

- `PauseState` places its panel 70% of the way down the free space, recomputed from the viewport every frame.
- `UseOutcome` and use errors are only logged (INFO).
- `DialogueBoxData::speaker` and `UIType` are set or stored but nothing varies them yet.

## 7. Source references

| Topic | File |
|---|---|
| Gameplay update | `games/pokemon_rpg/src/state/GameplayState.cpp` |
| Exploration's controls | `games/pokemon_rpg/src/state/ExplorationState.cpp` |
| A battle's controls | `games/pokemon_rpg/src/state/BattleState.cpp` |
| The menus opened by a key | `games/pokemon_rpg/src/state/PlayerMenus.cpp` |
| A battle's HUD | `games/pokemon_rpg/src/state/BattleHudRenderer.cpp` |
| Gameplay frame | `games/pokemon_rpg/src/state/GameplayRenderer.cpp` |
| Popups of hits and exp, the alert marker | `games/pokemon_rpg/src/state/FeedbackPopups.cpp` |
| The HUD's level-up notice | `games/pokemon_rpg/src/state/LevelUpNotice.cpp` |
| The line at a team's next Pokemon | `games/pokemon_rpg/src/state/SendOutNotice.cpp`, `games/pokemon_rpg/src/state/SendOutNoticeRenderer.cpp` |
| The fade of a battle | `games/pokemon_rpg/src/state/BattleFadeRenderer.cpp` |
| Tile layers | `games/pokemon_rpg/src/state/MapRenderer.cpp` |
| Health bars | `games/pokemon_rpg/src/state/HealthBarRenderer.cpp` |
| The battle's area | `games/pokemon_rpg/src/state/BattleAreaRenderer.cpp` |
| Aim marker | `games/pokemon_rpg/src/state/AimMarkerRenderer.cpp` |
| Shadows | `games/pokemon_rpg/src/state/ShadowRenderer.cpp` |
| Player HUD | `games/pokemon_rpg/src/state/PlayerHudRenderer.cpp`, `games/pokemon_rpg/src/state/HudBar.cpp` |
| The opponents' list | `games/pokemon_rpg/src/state/OpponentListRenderer.cpp` |
| Key map | `games/pokemon_rpg/src/state/GameplayBindings.cpp` |
| Overlays | `games/pokemon_rpg/src/state/PauseState.cpp`, `games/pokemon_rpg/src/state/InventoryState.cpp`, `games/pokemon_rpg/src/state/TeamState.cpp`, `games/pokemon_rpg/src/state/DialogueState.cpp` |
| Presenter | `games/pokemon_rpg/src/state/StateStackPresenter.cpp` |
| Menu helpers | `games/pokemon_rpg/include/pokemon_rpg/ui/UISystem.h`, `games/pokemon_rpg/src/ui/UISystem.cpp`, `games/pokemon_rpg/include/pokemon_rpg/ui/UILayoutResolver.h` |
