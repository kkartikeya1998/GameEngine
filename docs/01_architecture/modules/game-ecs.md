# game-ecs

Folders: `games/pokemon_rpg/include/pokemon_rpg/ecs/{animation,battle,collision,graphics,health,interaction,inventory,lifetime,movement,npc,player,presence}`,
`games/pokemon_rpg/src/ecs/...`. Layer `ecs`: may include `core`, `content`, `world`, `events`.

## 1. Overview

The game's components (plain structs, no base class) and systems (free functions taking `Registry&` and their inputs
explicitly: no file access, no static state, no `std::rand`). `registerGameComponents` lets
prefabs name the components in content (asset format [FORMAT §7](../../04_assets/FORMAT.md#7-components)), which is how every
entity of a scene and the player are built. The order systems run in is written in one place, the session schedule
([game-session](game-session.md)). How the battle components and systems work together: [game-battle](game-battle.md).

## 2. Components

| Area | Components |
|---|---|
| actor | `ActorIntentComponent` (actor_state M03a, D95: `move`, a direction scaled down to length 1, `sprint`, and the presses `locomotion` (M07b: a `LocomotionKind` to become), `jump`, `attack` (`std::optional<AttackRequest{slot, aim}>`, aim in world px; actor_state M03b) and `interact`, cleared every step by `ConsumeInputPresses` with `clearPresses`; added by `movement` and `wander`, D94; written by the `PlayerIntent` stage, `CreatureAISystem` and `BattleAISystem`; read by `MovementSystem`, `BattleDirector` (attack) and `InteractionSystem` (the player's interact); the session's frame bridge is one too), `ActionComponent` (actor_state M02, D90–D92: `state` is `Ready` or `UsingMove {move handle, clip, MotionState motion}`, `MotionState = std::variant<DashState>`; `kept`, an attack press refused for a moment, `optional<KeptAttack {slot, aim, left}>`, actor_state M04, D99; comes with `creature` and is re-added by `PlayerCarryOver`, Ready with nothing kept, D94) |
| player | `PlayerControlComponent` (a marker: this entity takes the player's input, which reaches it through its `ActorIntentComponent`; actor_state M03b) |
| movement | `FreeMovementComponent` (speed, sprint multiplier), `MovementStateComponent` (`Idle`, `Walking`, `Sprinting`: how it moves along the ground), `LocomotionComponent` (actor_state M06, D109: `mode`, a `std::variant<OnFoot, Flying>` (M07a), and `modes`, the `LocomotionKinds` it may enter (D110); `Flying {landing}` (M07b): a landing flyer eases down without the bob and is on foot at touchdown; `LocomotionRules::request` (from the intent's `locomotion` press, taken by `MovementSystem` unless hurt; a take-off only from the ground, a landing refused where a walker couldn't stand) and `touchDown` are the only writers of the mode; added by `movement` and `wander`, from `locomotion` if the prefab has one (else on foot); its profile, `LocomotionRules::profileOf`, gives `passable` (the tiles it crosses, asked by `MovementSystem`, the dash's `isFree` and `FreeSpot::settle`), `jumpAllowed`, the `VerticalModel` and the gait's clips (`MovementAnimationSystem`); without one an entity is on foot), `ElevationComponent` (H03: `z`, absolute, world px above the map's ground; the `floor` of its last step; `mode`, a `std::variant<Grounded, Airborne {z0, v0, t}, Hovering {base, t}>` (actor_state M07a, D111: a flyer's hover, entered and left only by `VerticalMotion`); `jumpBuffer`, a kept press; `recovery`). Runtime only: `creature` adds it |
| npc | `WanderAIComponent` (state, target, timers), `TileRestrictionComponent` (allowed tiles), `SwarmComponent` (swarm W01, D118: on an entity of its own, from `swarm`: the `leader`'s id (null: leaderless), the other `members`' ids, `spread`, `spacing`, `roam` and the `focus` the swarm gathers around, in world px; swarm W03: `rest`, the seconds until a leaderless swarm's next focus; W05: `mode`, whether it walks or flies, D124; group_battle G04: `fightAtOnce`, from `swarm.battle.atOnce`, how many fight at a time, or none if they fight one by one, D132) and `SwarmMemberComponent` (on the leader and every member: the swarm's entity), both tied together by `SceneSpawner`; the focus, the rest and the mode are written by `SwarmSystem`, the focus and the mode are read by `CreatureAISystem`; `NpcComponent` (trainer_battle T02, from `npc`: a marker for a character that isn't a creature; nothing reads it yet) |
| presence | `AwayComponent` (trainer_battle T02, D148: on an entity that is away, the `PositionComponent` it has no more; runtime only, written by `Presence`) |
| battle | `CreatureComponent` (species handle, level), `ExperienceComponent` (`exp`, the total; E05), `StatsComponent` (attack, defense, sp. attack, sp. defense, speed, type handles), `MovesetComponent` (up to 4 move handles by slot, `count`, and the creature's own `weights`, D175), `WildComponent` (marker), `TeamComponent` (trainer_battle T05, D157, from `team`, on a Pokemon that leads a team: its `field` in world px, from `SceneSpawner`; read by `BattleDirector::setupAgainst` and `BattleStage`, T06a), `MoveHit` (attacker, target, move handle: one entry of the session's hit buffer, D51, not a component), `DashState` (a dash under way, inside the user's `ActionComponent`: origin, dir, range, speed and reach in px (reach `kUnbounded` without one), windup s, phase `Windup`/`Out`/`Back`, travelled, hit; built by `MoveRunner`, advanced by `MoveMotionSystem`), `HealthBarAnchorComponent` (`offset`: image px above the position where the health bar sits, from the `healthBar` prefab component), and while a battle runs `CombatantComponent` (`side`, `cooldowns`, one per slot (D174); what it wants to do is its `ActorIntentComponent`'s `attack`), `HealthBarComponent` (`shown`, `hideTimer`) and `BattleAIComponent` (every opponent; `state`: an `AIState`, one of `AIWaiting`, `AIApproaching`, `AIAttacking` and `AIResting`, each with its own data, D172; filled by the director `moves`: an `AIMove` per move it knows, with its slot, reach, size, heights and timing, `aimsAhead` and `order`: its place in the roster, D168, D170; and which way round it circles), and for an opponent that hasn't joined yet `ReserveComponent` instead of the first two (empty; group_battle G02, D137), data only, added and removed by `BattleDirector`; `CreatureStats::at` (stats from base stats and level), `Experience` (`at`, `levelFor`, `yield`: the exp curves and the wild yield, E03) |
| interaction | `InteractableComponent` (`name`, `targetKey`, and `options`: interaction id, label, trigger `Press`, `Touch` or `Proximity` with a `radius` in px, each with its own `TriggerContact`), `WarpComponent` (scene id, spawn), `WorldItemComponent` (item id, quantity). A touch interactable and a warp keep a `TriggerContact` (the enter rule) |
| inventory | `InventoryComponent` (`ItemStack` list) |
| health | `HealthComponent` (`currentHP`, `maxHP`) |
| lifetime | `LifetimeComponent` (`remainingSeconds`) |
| animation, graphics | `FloatingTextComponent` (owner, offset, rise speed, the owner's last point, `followsHeight`: a marker follows the owner raised by its z, H04), `TextRenderComponent`, `SpriteFlashComponent` (`white` 0–1, runtime only: `GameplayRenderer` copies it into `ResolvedSprite::flash`, E07), `EffectPoseComponent` (z, rotation, mirrored, stretchX, and `part` with `cut`, the rows above or below a line: how a move's effect is drawn; `poseTowards(dir, z)`, D160), `OneShotEffect::spawn` (a clip played once, then gone: a sprite with a `LifetimeComponent`, no collider), `FaintComponent` (on the picture of a beaten opponent: the length of a blink, and the footprint for its shadow; D176), `bodyMiddle` (where an effect on a body goes), `CastEffectComponent` (whose windup a one-shot shows), `spriteDepth` (the y a sprite sorts by: its position plus its sort offset; with a `Floor`, at least `floor.depth + kFloorDepthStep` (1 px), the depth rule of H04) |

Engine components (`PositionComponent`, `VelocityComponent`, `CollisionComponent`, sprite and animation components)
are documented in [engine-ecs](engine-ecs.md).

## 3. Systems and functions

| Function | Does |
|---|---|
| `ActorRules::constraintsOf(registry, id)` | Pure (actor_state M01, D93): what an actor's state forbids, computed where it is used and never cached. `motionDriven` (its action moves it: `locksOf` of the `UsingMove`'s motion, through `std::visit`; the dash's is true), `moveLocked` (M05b, D105: Hurt; its move and jump requests are ignored, its z still falls), and `actionStart`: `Busy` (its `ActionComponent` is `UsingMove`) or `Hurt` over `Airborne` (an `ElevationComponent` that isn't grounded), else `None`. Asked by `MovementSystem`, `BattleAISystem` and `BattleDirector::useMove`. |
| `ActorAction::start`, `finish`, `interrupt`, `hurt`, `recover`, `isHurt`, `keep`, `runDownKept`, `dropKept`, `usingMove`, `motion<T>`, `homeOf` | The only writer of `ActionComponent` (actor_state M02, D92): `start(action, UsingMove)` only from `Ready` (false otherwise, nothing changes), `finish` back to `Ready`; `interrupt(action, InterruptReason)` (M05a, D103) ends a move early, back to `Ready`, and returns where its motion leaves the actor (an overload per motion type, `restOf`: the dash at its origin, for every reason), or none from `Ready`, for the caller to put it there; it ends a `Hurt` too (none: the battle's end leaves no one hurt, as nothing runs Hurt down outside a battle); `hurt(action, seconds)` (M05b, D101) interrupts a move (`Hit`), returns the same, and sets `Hurt {seconds}` (from Hurt it starts again); `recover(action, dt)` runs a Hurt down, `Ready` at 0 (called by `BattleDirector::update`); none of them touches `kept`. `keep` replaces the kept press, `runDownKept(action, dt)` takes `dt` off and drops it when none is left, `dropKept` forgets it (M04; used by `BattleDirector`). The queries take `const ActionComponent *` (nullptr is Ready): the move in use, its motion if it is a `T`, and `homeOf`, where the motion brings the user back (the dash's origin), which the camera holds (D60). `MoveMotionSystem` advances the motion in place. |
| `MovementSystem::update(registry, id, navigation, jump, dt)` | One path for every mover, the player and the AI alike (actor_state M03a): without an `ActorIntentComponent` or a `FreeMovementComponent` it does nothing. Leaves a motion-driven entity (`ActorRules`: a dash) alone: its jump press is dropped and its z waits. A move-locked one (hurt, M05b, D105) stands: velocity 0, no take-off, `Idle`, but its z steps as usual. Velocity is the intent's `move` (scaled down to length 1) × `speed` (× `sprintMultiplier` while `sprint`); a blocked axis is zeroed for everyone (D98), and the gait is written for everyone: `Idle` if it didn't move, else `Sprinting` or `Walking`. Moves one entity on three axes (H03): the take-off (`VerticalMotion::takeOff` with the intent's `jump` press, any mover), x, then y, each as a `Volume` at the entity's z against `INavigationQuery`'s bounds, terrain and blocking, then z (`VerticalMotion::step` over `navigation.floorUnder` where it ended up). After x and y every solid box under the footprint is below the feet, so coming down over one lands on its top and walking off a top falls. Without an `ElevationComponent` it moves at z 0. A step whose volume overlaps a solid entity or crosses a tile it can't is refused, so an entity that already overlaps can't move: see `FreeSpot`. |
| `VerticalMotion::arcOf(height, airTime)`, `jumpOf(config, tileSize)`, `verticalSpeed`, `progress`, `takeOff`, `step` | Pure (H03). The arc rises `height` world px and lands after `airTime` s: `v0 = 4h/T`, `g = 8h/T²`, in closed form (`z = z0 + v0·t − g·t²/2`). `takeOff(elevation, jump, pressed)`: a press is kept (`jumpBuffer = buffer`); a kept press takes off when grounded and out of recovery. `step(elevation, jump, floor, dt)`: grounded, the recovery runs down and a floor that dropped away starts a fall (v0 0); airborne, the kept press runs down and z follows the arc to the floor, where it lands into `recovery`. So a press in the air within `buffer` s of the landing waits out the recovery and then jumps (D84). `progress(airborne, arc)` = `(arc.v0 − vz)/(2·arc.v0)`, the jump clip's: 0 at the take-off, 0.5 at the apex (where a fall, v0 0, starts), 1 back at the take-off's height, more after; 0.5 without an arc (H05). |
| `Presence::leave(registry, spatial, entity)`, `comeBack(registry, spatial, navigation, entity, maxDistance)` | Takes an entity out of the world for a while and puts it back (trainer_battle T02, D148): see §6. Called by the session's `BattleStage` (T06a). |
| `FreeSpot::nearest(navigation, collider, position, self, traversal, maxDistance, z = 0)`, `FreeSpot::settle(registry, entity, navigation, maxDistance)` | The nearest free position (in bounds, passable, unblocked) in whole pixels, ring by ring, for an entity at height `z`, and moving an entity there (E09). `GameSession` settles a creature within a tile after its form changes. |
| `CreatureAISystem::update(registry, config, random, dt)` | Wander state machine: pick a target within 2 tiles, move, idle 2–4 s, sometimes hops in place (H07). It writes the creature's `ActorIntentComponent` only (actor_state M03a): `move` is the unit direction to the target while `Moving`, else zero; AIMovement moves it at its `FreeMovementComponent` speed (D97). `Jumping` starts with a `jump` press, only when the creature has an `ElevationComponent` and is grounded out of recovery, so AIMovement takes off with it in the same step and no press is kept; otherwise it idles again for `IDLE_TIMER_MIN`. In `Jumping` `move` is zero (MovementSystem carries z, MovementAnimationSystem plays `jump` from the elevation), and it ends when it is grounded again (or at once without an elevation), into `Idle` for `IDLE_TIMER_MIN`. A hop in place can't cross a low top. A flyer never hops (`ActorRules` `jumpAllowed`, D113): its hop roll idles again. A creature that may both walk and fly first rolls 1 in `MODE_CHANGE_CHANCE_DENOMINATOR` (4) at each idle end to ask for the other mode (the intent's `locomotion`), then idles for `IDLE_TIMER_MIN` (M07b, D110). Skips combatants and reserves (group_battle G03) (their wander state is kept; one mid-hop still lands, as AIMovement steps it). A creature of a swarm (swarm W02, D119) walks to places of its swarm instead: a member to a random point within `spread` of the focus, with `spacing` to the others' places if 8 tries find one; the leader to a tile in the territory. One whose place is more than `SWARM_SLACK_TILES` (0.25) beyond the spread (the leader: beyond the territory) is called: it sets off within `SWARM_CALL_DELAY` (0.4 s) without rolling for a hop or a landing, or turns at once if it walks. Its walk gives up after 1.5 times the time it needs plus 0.5 s (`WanderAIComponent::giveUpAfter`, D123) instead of 2 s. A member doesn't roll to land or take off: it asks for its swarm's `mode` if it may and doesn't have it (swarm W05, D124), within `SWARM_CALL_DELAY`. It takes off from where it is, also as it walks, and lands only near the focus and standing; a refused landing (water) is asked for again. Without a swarm nothing changes, the random draws included. |
| `SwarmSystem::update(registry, config, random, dt)`, `placeOf(registry, id)`, `clampToTerritory(registry, swarm, point)`, `tileInTerritory(registry, config, random, swarm, from)` | Where each swarm gathers (swarm W02, D120): drops its dead, passes a dead leader's lead to the first living member (D121), and sets `SwarmComponent::focus` to the leader's place, kept in the territory; and its `mode` to the leader's (`LocomotionRules::goalOf`: on foot once it lands); both unchanged while the leader fights or waits in reserve (group_battle G03). A leaderless swarm (swarm W03) rests at its focus for `REST_MIN`–`REST_MAX` (6–10) s, then goes on to `tileInTerritory`: a random tile within 2 tiles of it, inside the territory (8 tries, else it stays), which is also how `CreatureAISystem` picks the leader's targets. With a member that can both walk and fly, it then rolls 1 in 4 to change its mode (W05). Only a leaderless swarm with a member draws random numbers here. A place is the target of a creature that walks, else its position (a combatant's always). |
| `SwarmQuery::partyOf(registry, member, near)` | Pure (group_battle G04, D127, D136): who fights when a battle with `member` starts, as `SwarmParty {members, atOnce}` in joining order: `member`, the others by distance to `near`, the leader last; those without HP or away (no position, D148) left out. None without a swarm, for one without `battle`, or when `member` itself can't fight. Asked by `BattleDirector::setupAgainst`. |
| `CollisionQuery::volumeOf(collider, x, y, z)`, `spanOf(collider, z)` | The only place a collider becomes a `Volume`: its footprint (`resolve`) and the span `z + offsetZ` up by `sizeZ` (unbounded without a height). |
| `CollisionQuery::isAreaBlocked(registry, index, volume, self)` | Any solid box whose volume overlaps `volume`, found through the `SpatialIndex` by footprint. Other entities' volumes are taken at their `ElevationComponent::z` (0 without one). With `from`, a mover (it has an `ElevationComponent`) overlapping that already doesn't block: how one that came down on a Pokemon walks out. |
| `CollisionQuery::floorUnder(registry, index, volume, self)` | The `Floor` under `volume` (H03): the highest finite top above the ground and at or below its feet (`span.bottom`) of a solid box (not `self`, and not a mover's) whose footprint overlaps, with that entity's `spriteDepth` (its y without a sprite) as depth; else the ground (`{0, -inf}`). |
| `InteractionSystem::update(registry, index, player, events)` | When the player's `ActorIntentComponent` asks to `interact` (none: nothing), publishes one `InteractionRequested` with a candidate per `press` option of every interactable in reach: nearest entity first, then option order. `candidateOf` makes the menu label `"<name>: <label>"`. |
| `InteractionSystem::updateTouch(registry, player, events)`, `updateProximity(...)` | Publish `InteractionRequested` with one candidate when the player's box enters the zone of an armed `touch` option (the entity's box) or `proximity` option (the box inflated by the option's `radius`, in px): lowest entity id of several, then its first such option (`requestEntered`). |
| `WarpSystem::update(registry, player, scriptRunning, changeMap)` | Calls the injected `MapChangeFn` with a warp's scene and spawn when the player's box enters it (lowest id of several). An entry while a script runs is ignored. |
| `TriggerContacts::update<T>(registry, player, contactOf)` | The enter rule both use: a trigger is armed once the player is seen outside it and fires on the next overlap, so a player who arrives inside one must leave it first. |
| `ItemPickup::pickup(registry, grant, player, item)` | Grants a world item through the injected `ItemGrantFn` and destroys it if granted. |
| `InventoryRules` | Stacking rules on one `InventoryComponent` (`addItem`, `removeItem`, `countItem`). Only `InventoryService` calls the mutating ones. |
| `MovementAnimationSystem::update(registry, clips, arc)` | Picks the clip of every entity with a movement state and an animation, in this order: an entity using a move plays its `UsingMove::clip`, once (a finished attack clip isn't restarted); a hurt one plays `"hurt"` the same way, also in the air, or `idle` if its set has none (M05b, D108); an airborne one whose set has `"jump"` (`clips.clipOf`, the session's `AnimationSystem`) drives it at `VerticalMotion::progress` with the jump's `arc` (from the schedule, like MovementSystem's), held on the frame before the last until touchdown, so a fall from a top starts at the apex's frame; one grounded in its landing recovery and `Idle`, with `"jump"`, shows its last frame (the landing crouch); anything else plays `walk`, `run` or `idle` from the movement state. A set without `"jump"` keeps them in the air, and nothing is logged (H05). |
| `MoveMotionSystem::update(registry, navigation, spatial, hits, dt)` | The dash (B09, docs/05_battle §8.5): `Windup` lets `MovementSystem` move the user, its origin following and its direction turning to the aim it faces, until `windup` runs out, and the rest of that step goes to the out leg (H08). The out leg is swept in sub-steps of at most half the box's smallest side; the first opposing combatant touched (`sweepEntry`, lower id on a tie) stops it exactly at contact (0.01 px short if that spot rounds into a solid target, D61) and appends one `MoveHit`, if its span (`CollisionQuery::spanOf` at its `ElevationComponent` z) overlaps `[z, z + reach]` above the dasher's feet (D85); one above the reach isn't a contact, and its body blocks the dash like a wall if their spans overlap (it turns with no hit), else the dash goes on under it. A wall, the map edge or a solid non-combatant (the dasher's volume at its z, grounded as no move starts in the air) stops it just before; at its range it turns. The way back ends exactly at the origin and finishes the action (`ActorAction::finish`: `Ready`). A dasher that is no longer a combatant is interrupted (`ActorAction::interrupt(BattleEnded)`) and put at its origin: a fallback, as `BattleDirector`'s end interrupts it first (M05a, D104). Re-indexes each move; sets velocity along the dash for facing. Walks `each<ActionComponent>` (`get_if<DashState>`): it adds and removes no component (actor_state M02). |
| `WaveSystem::update(registry, limits, hits, dt)` | The area moves (Surf): runs down each cast (`WaveState`), makes its `WaveComponent` entity, and moves the waves, with one `MoveHit` per opposing combatant passed over whose span overlaps the wave's; a wave ends after its range, outside `limits` or when its attacker is no combatant, and leaves a `WaveEndComponent` entity there. |
| `ProjectileSystem::update(registry, navigation, spatial, limits, hits, dt)` | The projectiles (Ember): runs down each cast (`ProjectileState`), makes its `ProjectileComponent` entity in the middle of its user, and flies it, swept, to the first opposing combatant whose span overlaps its cube's (one `MoveHit`), or to a wall, a solid entity without an `ElevationComponent`, `limits` or its range; it leaves a `ProjectileEndComponent` entity there. `endAbandoned` as `WaveSystem`'s. `runCastWindups<TState>` (`CastWindup.h`) is the windup they and the bursts share; `aimCast`, its turn to the aim, the cones use too. |
| `BurstSystem::update(registry, navigation, spatial, limits, hits, dt)` | The bursts (Lava Plume, Whirlpool): runs down each cast (`BurstState`), makes its `BurstComponent` entity around its user or at the aim, and a `BurstStartComponent` for its art; ages the bursts, with one `MoveHit` per opposing combatant in the ellipse `reachOf`; a `groundOnly` one (Whirlpool, D178) lies at z 0 and hits only who stands on the map's ground. `endAbandoned` as `WaveSystem`'s. |
| `ConeSystem::update(registry, navigation, spatial, hits, dt)` | The cones (Flamethrower): runs down each cast (`ConeState`), then keeps its `ConeComponent` at its user, turned to the aim, with one `MoveHit` per opposing combatant in the triangle `triangleOf`, until its duration is over (it finishes the action) or the action ended before. Leaves a `ConeEndComponent` if it had come all the way out. `endAbandoned` as `WaveSystem`'s. |
| `MovePath`, `HitShape`, `AreaHits` | What stands in the way of a move that is no body (walls, props; `firstObstacle`, `reach`, `isClear`); an ellipse and a triangle against a box; the targets of a burst or cone. |
| `MoveEffectSystem::update(registry, assets)` | Gives each new wave and projectile the sprite, animation and pose of its move's `effects.travel` (clip `travel`), once; a move without one leaves it without a sprite. Turns each `WaveEndComponent` into a one-shot of the clip `end`, and each `ProjectileEndComponent` into one of `effects.impact`, or into two after a steep shot: thinner, the second mirrored (D165). Poses each cone's `travel` anew, as it turns, behind its user when it goes up and in front otherwise, and turns each `ConeEndComponent` into its `end`. Turns each `BurstStartComponent` into two one-shots of `effects.burst`: the back of the ring and its front (`EffectPart`, D167). |
| `MoveEffectSystem::updateCasts(registry, assets)` | A one-shot of `effects.cast` on every combatant that winds up (`ActorAction::isWindingUp`), following its body; left behind at the release, destroyed if the windup is cut short (D163). `MoveEffectSystem::hit(registry, assets, move, at)` plays `effects.hit`. |
| `BattleAISystem::update(registry, navigation, spatial, player, tuning, random, dt)` | The opponents' side of a battle (B11, D61). First it moves each fighting opponent's `AIState` on (D172): `AIWaiting` until a turn is free (at most `tuning.attackers` have one, D129; the longest waiting goes first, a tie: the lower `order`; a single opponent goes on in the same step), `AIApproaching` with the move it has drawn with `random` by their weights (D175) from those of its `moves` that are off cooldown (D174; a single one isn't drawn), `AIAttacking` while it uses it, `AIResting` for a random time of `tuning.rest` once that is over, also cut short, and until one of its moves is off cooldown. The turn is free again when the rest begins, or after `TURN_LIMIT` (3) s of approaching if others wait. One without a move takes no turn. Then it steers them: waiting it circles at `tuning.circle`, resting it stands or walks round the player at its distance (drawn, half of the rests each). A reserve circles at `tuning.reserveCircle`. One whose way round is blocked (the velocity `MovementSystem` zeroed, D98) turns round, at most every 0.5 s. `tuningOf(battle, tileSize)` gives the tuning in world px. A dasher or a hurt one (`moveLocked`, M05b) is left alone; one using any other move stands; without a move it stands still. Approaching, it draws another one after `CHOICE_LIMIT` (6) s out of reach. Out of reach, or with a wall or prop in the way of a projectile, burst or cone (`MovePath::isClear`, D169), it asks to walk towards the player's box centre (its intent's `move`, a unit vector; AIMovement moves it at its `FreeMovementComponent` speed, actor_state M03a); in reach (the move, going `REACH_FRACTION` 0.9 of its range towards the aim, touches the player's box: a sweep with `MoveMotionSystem::sweepEntry` of its own box for a dash, of the move's square or point for the others; the ellipse for a burst around it) it stops (a zero `move`) and sets `intent {attack, the move's slot, aim}` in every step until the move has begun, the aim being the player's box centre or, with `aimsAhead`, for a projectile and a burst with a range, where a walking player will be (D170). Components only. |
| `FaintEffect::spawn(registry, assets, fainted, battleConfig)`, `isHidden`, `seconds` | The picture of an opponent as it leaves the world (D176): a one-shot entity with copies of its position, direction, elevation, sprite and frame, playing `hurt` (`idle` if its set has none), without a collider. `isHidden` tells from its `LifetimeComponent` whether it is in the hidden part of one of its 3 blinks; `GameplayRenderer` and `ShadowRenderer` ask it. `seconds` is `hurtTime` + 6 × `faintBlink`. No system of its own. Called by `BattleDirector::defeat`. |
| `HealthBarSystem::update(registry, rate, dt)` | Moves each `HealthBarComponent::shown` towards `currentHP / maxHP` by at most `rate · dt` (`ease`, `targetOf`), never past it. A bar without a `HealthComponent` is left alone. Scheduled in PostUpdate with `battle.healthBar.easeRate` (B07). |
| `FloatingTextSystem::spawn`, `spawnMarker`, `removeMarkers`, `update`, `LifetimeSystem::update` | `spawn` makes a popup (text, colour, offset from its owner; 1.2 s, 16 px), used by the heal effect and `GameSession::popUp`. Popups follow their owner's position, or its last one once it is gone, rise and fade; `spawnMarker` (the "!") follows it raised by its `ElevationComponent::z` and neither rises nor fades, and `removeMarkers(owner)` destroys it (its owner leaves, D148); entities with a `LifetimeComponent` are destroyed at 0 (`collect`, so destroy is safe). |
| `registerGameComponents(components, random)` | Adds `movement`, `wander`, `creature`, `wild`, `npc`, `health`, `healthBar` (needs a sprite), `inventory`, `playerControl`, `interactable`, `worldItem` and `warp` to a `ComponentRegistry`. `warp` and a `touch` interactable need a collider that isn't solid. `movement` and `wander` also add velocity, direction (down), movement state, an `ActorIntentComponent` and an on-foot `LocomotionComponent`. `creature` rolls its level through `random` at spawn and adds stats, a moveset (its own `moves`, or else the species'), an `ElevationComponent` (grounded, z 0; D83) and, without `health`, full health. |
| `takePlayerCarryOver`, `applyPlayerCarryOver` | Copy the player's inventory and health, and (E05) its `CreatureComponent`, `ExperienceComponent` and `StatsComponent` when it has them, and give them to the new player after a scene change. |

## 4. Class relationships

```mermaid
classDiagram
    class PlayerCarryOver {
        +inventory InventoryComponent
        +health HealthComponent
        +creature optional~CreatureComponent~
        +experience optional~ExperienceComponent~
        +stats optional~StatsComponent~
    }
    class InventoryComponent {
        +items vector~ItemStack~
    }
    class ItemStack
    class HealthComponent
    class InteractableComponent {
        +interactionId string
        +targetKey string
    }
    class WorldItemComponent
    class InteractionSystem {
        <<namespace>>
        +update(Registry, SpatialIndex, EntityID, EventBus)
    }
    class SpatialIndex
    class INavigationQuery
    class MovementSystem {
        <<namespace>>
        +update(Registry, EntityID, INavigationQuery, Jump, float)
    }
    class VerticalMotion {
        <<namespace>>
        +takeOff(ElevationComponent, Jump, bool) bool
        +step(ElevationComponent, Jump, Floor, float)
    }
    class ItemPickup {
        <<namespace>>
        +pickup(Registry, ItemGrantFn, EntityID, EntityID)
    }
    class InteractionRequested

    PlayerCarryOver "1" *-- "1" InventoryComponent
    PlayerCarryOver "1" *-- "1" HealthComponent
    InventoryComponent "1" *-- "0..*" ItemStack
    InteractionSystem ..> SpatialIndex : query
    InteractionSystem ..> InteractableComponent : reads
    InteractionSystem ..> InteractionRequested : publishes
    MovementSystem ..> INavigationQuery : asks
    MovementSystem ..> VerticalMotion : z
    MovementSystem ..> ActorIntentComponent : moves by
    ItemPickup ..> WorldItemComponent : reads, destroys the entity
```

Systems own nothing between calls. Cross-entity links are `EntityID` values (`FloatingTextComponent::owner`,
`InteractionCandidate::target`); a system checks them with `alive` or a null `get`.

## 5. Runtime flow: interaction detection

```mermaid
flowchart TD
    A["FixedUpdate: InteractionDetect"] --> B{"the player's ActorIntentComponent: interact?"}
    B -- "no" --> Z["return"]
    B -- "yes" --> C["player Position + Collision, reach box = player box grown by 8 px"]
    C --> D["SpatialIndex::query(reach box)"]
    D --> E{"candidate is the player or not Interactable?"}
    E -- "yes" --> D
    E -- "no" --> F{"has Position + Collision and its box overlaps the reach box?"}
    F -- "no" --> D
    F -- "yes" --> G["keep it with the squared distance between box centres"]
    G --> D
    D -- "done" --> S["stable sort by distance (ties: lower id, the query's order)"]
    S --> H{"any press option?"}
    H -- "yes" --> I["publish InteractionRequested(player, a candidate per press option, nearest entity first)"]
```

The press is consumed at the end of the first fixed step after it (`ConsumeInputPresses`), so one press makes at most
one request; the director picks from its candidates. What happens next is in [game-domain](game-domain.md).

## 6. Notes and risks

- `CreatureComponent`, `StatsComponent`, `MovesetComponent` and `WildComponent` exist ahead of the
  features that use them (damage from B08). Nothing reads `HealthBarComponent::hideTimer`
  yet; a bar lives exactly as long as its `CombatantComponent`.
- `registerGameComponents` keeps a reference to its `Random`, which must outlive the registry (`PokemonGame` owns both).
- Collision boxes default to `solid: true`; pickups need `"solid": false` or the player can't overlap them. For warps
  and touch interactables a solid collider is a load error.
- The enter rule's state (`TriggerContact::armed`) lives in the trigger's component and dies with the registry on a
  scene change, which is what makes "arrived on it" need no session state.
- **An entity can be away** (D148): it has an `AwayComponent` instead of its `PositionComponent`. Everything that draws,
  moves, hits or triggers asks for a position, so it needs no check, and neither must a new system: look one certain
  entity's position up with `get` and expect null. Two things do care. `SwarmQuery::partyOf` leaves out who has no
  position, or it would join a battle unseen and out of reach. And its "!" goes as it leaves (`removeMarkers`), while a
  popup finishes where it was, as over one that fainted.
- `Presence::comeBack` puts a solid entity at the nearest free spot if its place is taken, and unarms its triggers (D48),
  as nobody saw the player outside them meanwhile. It reads the `SpatialIndex` as it is: whoever was moved in the same
  step must be re-indexed before. `leave` and `comeBack` change the position pool, so neither may run inside an `each`.

## 7. Source references

| Topic | File |
|---|---|
| Nearest interactable, touch | `games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/InteractionSystem.h`, `games/pokemon_rpg/src/ecs/interaction/InteractionSystem.cpp` |
| Warps and the enter rule | `games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/WarpSystem.h`, `games/pokemon_rpg/src/ecs/interaction/WarpSystem.cpp`, `games/pokemon_rpg/include/pokemon_rpg/ecs/interaction/TriggerContact.h` |
| Movement and navigation | `games/pokemon_rpg/include/pokemon_rpg/ecs/movement/MovementSystem.h`, `games/pokemon_rpg/src/ecs/movement/MovementSystem.cpp`, `games/pokemon_rpg/include/pokemon_rpg/ecs/movement/VerticalMotion.h`, `games/pokemon_rpg/src/ecs/movement/VerticalMotion.cpp`, `games/pokemon_rpg/include/pokemon_rpg/ecs/movement/ElevationComponent.h`, `games/pokemon_rpg/include/pokemon_rpg/ecs/movement/LocomotionComponent.h`, `games/pokemon_rpg/include/pokemon_rpg/ecs/movement/LocomotionRules.h`, `games/pokemon_rpg/src/ecs/movement/LocomotionRules.cpp` |
| Wander AI | `games/pokemon_rpg/include/pokemon_rpg/ecs/npc/CreatureAISystem.h`, `games/pokemon_rpg/src/ecs/npc/CreatureAISystem.cpp` |
| Swarms | `games/pokemon_rpg/include/pokemon_rpg/ecs/npc/SwarmComponent.h`, `games/pokemon_rpg/include/pokemon_rpg/ecs/npc/SwarmSystem.h`, `games/pokemon_rpg/src/ecs/npc/SwarmSystem.cpp`, `games/pokemon_rpg/include/pokemon_rpg/ecs/npc/SwarmQuery.h`, `games/pokemon_rpg/src/ecs/npc/SwarmQuery.cpp` |
| Popups, clip choice | `games/pokemon_rpg/include/pokemon_rpg/ecs/animation/FloatingTextSystem.h`, `games/pokemon_rpg/src/ecs/animation/FloatingTextSystem.cpp`, `games/pokemon_rpg/include/pokemon_rpg/ecs/animation/MovementAnimationSystem.h`, `games/pokemon_rpg/src/ecs/animation/MovementAnimationSystem.cpp` |
| Health bar easing | `games/pokemon_rpg/include/pokemon_rpg/ecs/battle/HealthBarSystem.h` |
| Actor state | `games/pokemon_rpg/include/pokemon_rpg/ecs/actor/ActionComponent.h`, `ActorAction.h`, `ActorRules.h`, `games/pokemon_rpg/src/ecs/actor/` |
| The dash | `games/pokemon_rpg/include/pokemon_rpg/ecs/battle/DashState.h`, `games/pokemon_rpg/src/ecs/battle/MoveMotionSystem.cpp` |
| The battle AI | `games/pokemon_rpg/include/pokemon_rpg/ecs/battle/BattleAISystem.h`, `games/pokemon_rpg/src/ecs/battle/BattleAISystem.cpp` |
| Components in content | `games/pokemon_rpg/include/pokemon_rpg/ecs/GameComponents.h`, `games/pokemon_rpg/src/ecs/GameComponents.cpp` |
| Being away | `games/pokemon_rpg/include/pokemon_rpg/ecs/presence/Presence.h`, `AwayComponent.h`, `games/pokemon_rpg/src/ecs/presence/Presence.cpp` |
| What the player keeps on a scene change | `games/pokemon_rpg/include/pokemon_rpg/ecs/player/PlayerCarryOver.h`, `games/pokemon_rpg/src/ecs/player/PlayerCarryOver.cpp` |
