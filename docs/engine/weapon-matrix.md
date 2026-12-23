# Weapon coverage by mode

[Results, limits and reproduction](weapon-validation.md) · [Read-only inventory](../../port/tools/tests/weapon_inventory.py) · [Cache inputs](../../port/tools/tests/weapon_replay.py) · [Executable checks](../../port/tools/tests/weapon_replay.cpp)

The local 360 disc set provided 11 campaign caches including cinematics and 11 multiplayer caches. The scan found **66 weapon paths**. Of those, 56 had 65 barrels between them. The other ten appear [below](#weapons-without-barrels). The four thrown grenade families are separate projectile records. This is a dependency inventory. A map can contain an unused tag. Presence does not prove availability to a player, campaign AI or Forge. The scan excludes shared containers, the menu, DLC outside this folder, mods and subsequent title updates. Identical selected inputs across maps share one test. The inventory prints level membership and full paths.

**Reading the tables.** C and M indicate presence in campaign and multiplayer. The trigger numbers come from [weapon definitions](../../include/items/weapon_definitions.h) and the update switch including [case 4](../../tu/objectslibxbox/weapons.cpp#L989). Here 0 generally holds fire, 1 rearms on release, 2 uses analog selection, 3 charges, 4 selects by zoom on a new press and 6 charges with a separate firing barrel. Multiple entries follow trigger or barrel order, counted from zero. Names like Mauler for `excavator` are player-facing aliases. Numeric behaviour and path are the reproducible identification.

Each route is **both the expected and observed result** for one fresh direct [`weapon_barrel_fire`](../../tu/objectslibxbox/weapons.cpp#L4470) and [`weapon_barrel_create_projectiles`](../../tu/objectslibxbox/weapons.cpp#L4907). In each of six cases per barrel, the test checks the loaded debit, projectile creations reaching initial update and fire event requests. It ran at 30 and 60 simulation ticks per second. Both rates agreed in all 390 cases. A launch here means one initial update per tested projectile barrel, even for a shotgun. Pellet distribution comes later. Zero debit refers only to the magazine. Battery and heat are separate.

| Route from barrel prediction field | Local simulation 1 | Predicted 4 | Ordinary authority 5 |
| --- | --- | --- | --- |
| 0 | Launch | Event only | Queue only |
| 1 | Launch | Launch | Launch |
| 2 | Launch | Launch and event | Queue only |
| No projectile | None | Event only for type 0 | Queue only for type 0 |

**Confidence** is high for the direct calls with these inputs. A count in the observation column adds a controlled trigger test with moderate confidence for that mode. Unless stated otherwise it counts initial updates in the first second after one press held down, 30 / 60 Hz, local mode. Only the [BR](weapon-validation.md#battle-rifle) connects its trigger to flight, direct damage and the hit counter. The [separate effect tests](weapon-validation.md#blast-and-cover) also check the available direct and detonation bounds for these barrels. “Barrel only” describes the firing test, which bypasses trigger selection. Direct means the primary projectile’s collision effect passed all six isolated shield checks. Blast means the detonation effect passed those checks and the three cover cases at both rates, except for the Hunter’s zero bounds without a positive radius range. None means there was no such reference on the primary projectile. No row has an independent Xbox execution baseline.

## Foot weapons and support

| Weapon and mode | Maps | Trigger | Route | Loaded debit | Effect checks | Observed beyond dispatch and remaining gap |
| --- | --- | --- | --- | --- | --- | --- |
| Battle rifle, single burst | CM | 4 | 2 | 1 per round | Direct | Three rounds at both rates through [host and prediction](weapon-validation.md#battle-rifle). Zoom transitions and actual cone draws open |
| Assault rifle | CM | 0 | 1 | 1 | Direct | 10 / 10. Sustained accuracy open |
| Carbine | CM | 4 | 2 | 1 | Direct | 1 / 1. Shared host error guard checked separately. Zoom open |
| Magnum | CM | 1 | 2 | 1 | Direct | 1 / 1. [Paired scale](weapon-validation.md#two-hands-and-reloads) 0.7. Headshots open |
| SMG | CM | 0 | 1 | 1 | Direct | 15 / 15. Paired 0.9. Recoil open |
| Spiker (spike_rifle) | CM | 0 | 1 | 1 | Direct | 8 / 8. Paired 0.8. Deflection open |
| Mauler (excavator) | CM | 1 | 2 | 1 | Direct | 1 / 1. Paired 0.7. Pellet spread open |
| Plasma rifle | CM | 0 | 1 | 0 | Direct | 7 / 8. Paired 0.8. [Misfire tested](weapon-validation.md#wear-and-charge), overheat cycle open |
| Plasma pistol tap / charged | CM | 2 | 2 / 0 | 0 / 0 | Direct / direct | [Charge, cancel, wear, target selection and tap floor](weapon-validation.md#wear-and-charge). Homing and EMP open |
| Needler | CM | 0 | 1 | 1 | Direct | 9 / 10. [Grouped detonation](projectile-flight.md#detonation-and-cover) exercised separately. Named threshold open |
| Shotgun | CM | 1 | 2 | 1 | Direct | 1 / 1. [Shared multi-ray tests](projectile-flight.md) only for pellet behaviour. Shell insertion open |
| Sniper rifle | CM | 1 | 2 | 1 | Direct | 1 / 1. [Precision entry checks](../../port/tools/HIT_REGISTRATION.md) separate. Material chain open |
| Beam rifle | CM | 1 | 2 | 0 | Direct | 1 / 1. Precision entry checks separate. Heat pacing open |
| Brute Shot | CM | 1 | 2 | 1 | Blast | 1 / 1. Bounce, blade and splash open |
| Rocket launcher | CM | 1 | 0 | 1 | Blast | 1 / 1. [Cover](weapon-validation.md#blast-and-cover) tested with cache radii. Actual map occlusion open |
| Fuel rod gun (flak_cannon) | CM | 1 | 0 | 1 | Blast | 1 / 1. Arming and bounce open |
| Spartan Laser, charge / discharge | CM | 6 | 1 / 2 | 0 / 0 | None / blast | Three-second hold gave 25 / 50 charge launches and five discharge launches each. Beam damage open |
| Overloaded Spartan Laser | C | 6 | 1 / 2 | 0 / 0 | None / blast | Same launch counts. Mission scripting and depletion open |
| Sentinel beam (sentinel_gun) | CM | 0 | 1 | 0 | Direct | Barrel only. Continuous damage open |
| Flamethrower | CM | 0 | 0 | 0 | Direct | Barrel only. Persistent burning open |
| Machine gun turret, carried | CM | 0 | 1 | 1 | Direct | 7 / 7. Detachment open |
| Machine gun turret, integrated | CM | 0 | 1 | 0 | Direct | Barrel only. Seat and heat open |
| Plasma cannon, carried | CM | 0 | 1 | 1 | Direct | Barrel only. Detachment open |
| Plasma cannon, integrated | CM | 0 | 1 | 0 | Direct | Barrel only. Heat open |
| Missile pod, carried, barrels 0 / 1 | CM | 1 | 0 / 2 | 1 / 1 | Blast / blast | 1 / 1 on barrel 0. Lock and alternate selection open |
| Missile pod, integrated, barrels 0 / 1 | C | 1 | 0 / 2 | 1 / 1 | Blast / blast | Barrel only. Mount and tracking open |

## Vehicle, AI and map weapons

All rows below bypassed trigger selection. The effect checks ran separately. Seat assignment, pilot or gunner input, muzzle transforms, AI choice, target tracking and a joined path to vitality remain open. The [vehicle tests](vehicle-reviews.md) cover separate movement decisions. The inventory also lists vehicle tags without independent weapon records, including passenger platforms. A passenger firing a held gun uses that gun's row. Ramming uses [impact logic](impact-reviews.md).

| Weapon or tag | Maps | Trigger | Route | Loaded debit | Effect checks | Specific limit |
| --- | --- | --- | --- | --- | --- | --- |
| Banshee gun / bomb | CM | 0 / 1 | 1 / 0 | 0 | Direct / blast | Bomb cooldown |
| Hornet guns / missiles | CM | 0 / 1 | 1 / 0 | 0 | Direct / blast | Lock and salvo |
| Ghost gun | CM | 0 | 1 | 0 | Direct | Boost veto |
| Chopper gun | CM | 0 | 1 | 0 | Blast | Alternating muzzles |
| Prowler (vehicle path mauler), anti-infantry | CM | 0 | 1 | 0 | Direct | Turret aim |
| Warthog chaingun | CM | 0 | 1 | 0 | Direct | Spin-up |
| Warthog Gauss | CM | 1 | 2 | 0 | Blast | Penetration |
| Scorpion cannon | CM | 1 / 0 | 2 | 0 | Blast | Second trigger has no selected barrel |
| Scorpion anti-infantry | CM | 0 | 1 | 0 | Direct | Gunner |
| Wraith mortar | CM | 1 | 0 | 0 | Blast | Arc |
| Wraith anti-air | CM | 0 | 0 | 0 | Blast | Volley |
| Wraith anti-infantry | CM | 0 | 1 | 0 | Direct | Gunner |
| Shade | CM | 0 | 1 | 0 | Direct | Traverse |
| Pelican rocket pod | C | 0 | 1 | 0 | Blast | Scripted salvos |
| Phantom plasma turret | C | 0 | 0 | 0 | Direct | Friendly and enemy use |
| Scarab head turret | C | 3 | 0 | 0 | Blast | Secondary projectile reference omitted |
| Scarab main turret | C | 3 | 0 | 0 | Blast | Charge |
| Hunter particle cannon | C | 2 | 0 | 0 | Direct and zero blast bounds | Secondary projectile reference omitted |
| Flood ranged weapon | C | 0 | 2 | 0 | Direct | AI aim |
| Monitor beam | C | 0 | 1 | 0 | Direct | Scripted damage |
| Monitor welder | C | 0 | 0 | 0 | Direct | Utility effects |
| Sentinel aggressor welder | C | 0 | 0 | 0 | Direct | Utility effects |
| Auto-turret beam | C | 0 | 1 | 0 | Direct | Autonomous selection |
| Behemoth chaingun | M | 0 | 1 | 0 | Direct | Map activation |
| Shrine defender minelayer, both barrels | M | 0 / 0 | 0 / 0 | 0 | None | Mine activation |
| Snowbound defender (cov_defender_integrated) | M | 0 | 0 | 0 | Direct | Boundary enforcement |
| Security camera, both barrels | CM | 2 | 0 / 0, no projectile | 0 | None | Distributed event only. Utility behaviour open |
| Mongoose horn | CM | 0 | 1, no projectile | 0 | None | No launch. Audio open |
| Warthog horn | CM | 0 | 1, no projectile | 0 | None | No launch. Audio open |
| Behemoth horn | M | 0 | 1, no projectile | 0 | None | No launch. Audio open |

## Weapons without barrels

The inventory confirmed zero barrels for each entry. Confidence is high in the structural result. Individual behaviour remains unverified. The [shared melee tests](impact-reviews.md) check prediction and velocity limits. The [reload checks](weapon-validation.md#two-hands-and-reloads) start at the melee interruption helper.

| Item | Maps | Expected route to investigate | What remains |
| --- | --- | --- | --- |
| Energy sword | CM | Melee strike and lunge | Reach, trade, energy |
| Depleted sword (energy_blade_useless) | CM | Melee strike | Depleted hit |
| Gravity hammer | CM | Strike and area effects | Impulse, splash, energy |
| Assault bomb | M | Carrier melee and mode logic | Arming and explosion |
| Ball | M | Carrier melee | Damage and credit |
| Flag | M | Carrier melee | Damage and credit |
| Primary skull | C | Held objective | Strike and pickup |
| Secondary skull | C | Held objective | Strike and pickup |
| Machine gun turret, undeployed | C | Deployment | Transition |
| Plasma cannon, undeployed | C | Deployment | Transition |

## Thrown grenades

All four were present in both sets. The [timer check](../../port/tools/tests/weapon_contacts.cpp) supplies the condition after one unarmed step and reads the installed start mode, minimum, timer and presence of a detonation damage reference. It checks deletion within one tick of the nominal duration, plus the area call. Counts start with the first qualifying update. Confidence is moderate for the isolated fuse. [Blast and penetration results](weapon-validation.md#blast-and-cover) use independent scenes. Frag, plasma and spike also passed the blast checks above.

| Grenade | Expected start and duration | Updates at 30 / 60 Hz | Area requests per run | Remaining gap |
| --- | --- | --- | --- | --- |
| Frag | Grounded, 0.5 s | 15 / 30 | 1 | Real bounce and cover |
| Plasma | Stopped, 0.9 s | 28 / 55 | 1 | Attachment can also start timing |
| Spike (claymore) | Stopped, 0.65 s | 20 / 39 | 1 | Fragment pattern and attachment |
| Firebomb | Collision, 0.05 s | 2 / 3 | 0 | Primary, secondary and tertiary effect chain. Zero direct area calls cannot establish zero fire damage |
