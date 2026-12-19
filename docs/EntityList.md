# Entity classes in the game files

Every object class defined in the Steam build's `.lvl` files (`GameData\Data\_LVL_PC`), extracted from
their `entc` (entities), `wpnc` (weapons), `ordc` (ordnance) and `expc` (explosions) chunks.
Totals: 670 entities, 147 weapons, 121 ordnance, 124 explosions.

**Spawning:** `SWBFE_Spawn(name, x, y, z, yaw)` works for *entity* classes (the tables below), and only
for classes the current map has loaded:

- **Common** classes are always loaded (power-ups, turrets, mines, command posts).
- **Side** classes are loaded when the mission script calls `ReadDataFile("SIDE\\all.lvl", "all_inf_soldier", ...)`.
  Only the classes named in that call are loaded, so most of a side is not available on a given map.
  Use `SWBFE_OnMapLoad` + `ReadDataFile` to load extra ones (see LuaProps.md).
- **Map** classes exist only on that map.

`SWBFE_ClassExists(name)` tells you whether a class is loaded right now. Weapons, ordnance and
explosions are listed for reference; they are not spawned as standalone objects.

Base class meanings: `soldier` infantry, `hover`/`walker`/`flyer`/`commandwalker`/`commandhover` vehicles,
`armedbuilding` turrets, `powerupitem` pick-ups, `powerupstation` recharge stations, `commandpost`
command posts, `prop`/`building`/`destructablebuilding` scenery, `mine` mines, `vehiclespawn` vehicle spawners.

## Common (always loaded)

| Entity class | Base |
|---|---|
| `com_weap_gunturret` | armedbuilding |
| `com_bldg_controlzone` | commandpost |
| `com_bldg_invisible_controlzone` | commandpost |
| `com_bldg_major_controlzone` | commandpost |
| `com_bldg_untakeable_controlzone` | commandpost |
| `com_prop_barrier_02` | destructablebuilding |
| `com_holo_controlzone` | hologram |
| `com_holo_trap` | hologram |
| `com_holo_turret` | hologram |
| `com_holo_wall` | hologram |
| `com_weap_inf_empmine` | mine |
| `com_weap_inf_landmine` | mine |
| `com_weap_inf_seismic_mine` | mine |
| `com_item_powerup_ammo` | powerupitem |
| `com_item_powerup_dual` | powerupitem |
| `com_item_powerup_health100` | powerupitem |
| `com_item_powerup_health25` | powerupitem |
| `com_item_healthrecharge` | powerupstation |
| `com_item_vehiclerecharge` | powerupstation |
| `com_item_weaponrecharge` | powerupstation |
| `com_inv_col_16` | prop |
| `com_inv_col_32` | prop |
| `com_inv_col_64` | prop |
| `com_inv_col_8` | prop |
| `com_prop_buildzone` | prop |
| `com_snd_amb_static` | SoundAmbienceStatic |
| `com_snd_amb_streaming` | SoundAmbienceStreaming |
| `com_item_vehicle_pad` | vehiclepad |
| `com_item_vehicle_spawn` | vehiclespawn |

**Weapons (1):** `com_weap_bldg_gunturret`

**Ordnances (1):** `com_weap_bldg_gunturret_ord`

**Explosions (8):** `com_bldg_gunturret_exp`, `com_inf_rechargedroid_exp`, `com_weap_bldg_gunturret_exp`, `com_weap_inf_empmine_exp`, `com_weap_inf_landmine_destroyed_exp`, `com_weap_inf_landmine_exp`, `com_weap_inf_seismic_mine_exp`, `com_weap_ord_exp`

## Side all: Rebel Alliance (SIDE\\all.lvl)

| Entity class | Base |
|---|---|
| `all_hover_hovernaut` | commandhover |
| `all_droid_R2D2` | droid |
| `all_weap_inf_remotedroid_ord` | droid |
| `all_fly_kwing` | flyer |
| `all_fly_snowspeeder` | flyer |
| `all_fly_xwing` | flyer |
| `all_fly_ywing` | flyer |
| `all_hover_combatspeeder` | hover |
| `tat_hover_landspeeder` | hover |
| `all_weap_inf_remote_charge_dispenser_ord` | mine |
| `all_inf_lukeskywalker` | soldier |
| `all_inf_lukeskywalkersnow` | soldier |
| `all_inf_marksman` | soldier |
| `all_inf_marksmanjungle` | soldier |
| `all_inf_marksmansnow` | soldier |
| `all_inf_pilot` | soldier |
| `all_inf_smuggler` | soldier |
| `all_inf_smugglersnow` | soldier |
| `all_inf_soldier` | soldier |
| `all_inf_soldierdesert` | soldier |
| `all_inf_soldierjungle` | soldier |
| `all_inf_soldiersnow` | soldier |
| `all_inf_soldierurban` | soldier |
| `all_inf_vanguard` | soldier |
| `all_inf_vanguardjungle` | soldier |
| `all_inf_vanguardsnow` | soldier |
| `all_walk_tauntaun` | walker |

**Weapons (34):** `all_weap_fly_kwing_bomb`, `all_weap_fly_kwing_conc`, `all_weap_fly_kwing_laser`, `all_weap_fly_kwing_miss`, `all_weap_fly_snowspeeder_cannon`, `all_weap_fly_snowspeeder_reargun`, `all_weap_fly_xwing_cannon`, `all_weap_fly_xwing_ptorpedo`, `all_weap_fly_ywing_bomb`, `all_weap_fly_ywing_cannon`, `all_weap_hover_combatspeeder_cannon`, `all_weap_hover_combatspeeder_cannon1`, `all_weap_hover_combatspeeder_missile`, `all_weap_hover_hovernaut_blaster`, `all_weap_hover_hovernaut_cannon1`, `all_weap_hover_hovernaut_missile`, `all_weap_inf_bowcaster`, `all_weap_inf_crackgrenade`, `all_weap_inf_fusioncutter`, `all_weap_inf_mine_dispenser`, `all_weap_inf_mortar_launcher`, `all_weap_inf_pistol`, `all_weap_inf_powerup_dispenser`, `all_weap_inf_remote_charge_dispenser`, `all_weap_inf_remotedroid`, `all_weap_inf_remotedroid_blaster`, `all_weap_inf_remotedroid_destruct`, `all_weap_inf_rifle`, `all_weap_inf_shotgun`, `all_weap_inf_sniperrifle`, `all_weap_inf_thermaldetonator`, `all_weap_inf_torpedo_launcher`, `all_weap_lightsaber`, `all_weap_lightsaber_blue`

**Ordnances (28):** `all_weap_fly_kwing_bomb_ord`, `all_weap_fly_kwing_conc_ord`, `all_weap_fly_kwing_laser_ord`, `all_weap_fly_kwing_miss_ord`, `all_weap_fly_snowspeeder_cannon_ord`, `all_weap_fly_snowspeeder_reargun_ord`, `all_weap_fly_xwing_cannon_ord`, `all_weap_fly_xwing_ptorpedo_ord`, `all_weap_fly_ywing_bomb_ord`, `all_weap_fly_ywing_cannon_ord`, `all_weap_hover_combatspeeder_cannon1_ord`, `all_weap_hover_combatspeeder_cannon_ord`, `all_weap_hover_combatspeeder_missile_ord`, `all_weap_hover_hovernaut_blaster_ord`, `all_weap_hover_hovernaut_cannon1_ord`, `all_weap_hover_hovernaut_missile_ord`, `all_weap_inf_bowcaster_ord`, `all_weap_inf_bowcaster_ord_high`, `all_weap_inf_crackgrenade_ord`, `all_weap_inf_mortar_launcher_ord`, `all_weap_inf_orbital_attack_salvo_ord`, `all_weap_inf_pistol_ord`, `all_weap_inf_remotedroid_blaster_ord`, `all_weap_inf_rifle_ord`, `all_weap_inf_shotgun_ord`, `all_weap_inf_sniperrifle_ord`, `all_weap_inf_thermaldetonator_ord`, `all_weap_inf_torpedo_launcher_ord`

**Explosions (26):** `all_droid_R2D2_exp`, `all_fly_snowspeeder_exp`, `all_fly_ywing_exp`, `all_hover_combatspeeder_exp`, `all_hover_hovernaut_exp`, `all_weap_fly_kwing_bomb_exp`, `all_weap_fly_kwing_conc_exp`, `all_weap_fly_kwing_laser_exp`, `all_weap_fly_kwing_miss_exp`, `all_weap_fly_snowspeeder_cannon_exp`, `all_weap_fly_xwing_cannon_exp`, `all_weap_fly_xwing_ptorpedo_exp`, `all_weap_fly_ywing_bomb_exp`, `all_weap_fly_ywing_cannon_exp`, `all_weap_hover_combatspeeder_cannon1_exp`, `all_weap_hover_combatspeeder_cannon_exp`, `all_weap_hover_combatspeeder_missile_exp`, `all_weap_hover_hovernaut_blaster_exp`, `all_weap_hover_hovernaut_missile_exp`, `all_weap_inf_crackgrenade_exp`, `all_weap_inf_mortar_launcher_exp`, `all_weap_inf_orbital_attack_salvo_exp`, `all_weap_inf_remote_charge_dispenser_exp`, `all_weap_inf_remotedroid_exp2`, `all_weap_inf_thermaldetonator_exp`, `all_weap_inf_torpedo_launcher_exp`

## Side cis: CIS / droid army (SIDE\\cis.lvl)

| Entity class | Base |
|---|---|
| `cis_hover_mtt` | commandhover |
| `cis_weap_inf_remotedroid_ord` | droid |
| `cis_fly_droidfighter` | flyer |
| `cis_fly_fedlander_DOME` | flyer |
| `cis_fly_geofighter` | flyer |
| `cis_fly_maf` | flyer |
| `cis_hover_aat` | hover |
| `cis_hover_stap` | hover |
| `cis_tread_hailfire` | hover |
| `cis_inf_assassindroid` | soldier |
| `cis_inf_assault` | soldier |
| `cis_inf_battledroid` | soldier |
| `cis_inf_battledroid_av` | soldier |
| `cis_inf_battledroid_inf` | soldier |
| `cis_inf_battledroid_pilot` | soldier |
| `cis_inf_battledroid_sniper` | soldier |
| `cis_inf_countdooku` | soldier |
| `cis_inf_pilotdroid` | soldier |
| `cis_walk_spider` | walker |
| `cis_inf_droideka` | walkerdroid |

**Weapons (30):** `cis_weap_fly_droidfighter_cannon`, `cis_weap_fly_geofighter_cannon`, `cis_weap_fly_maf_cannon`, `cis_weap_fly_maf_laser`, `cis_weap_fly_maf_torpedo`, `cis_weap_hover_aat_cannon`, `cis_weap_hover_aat_launcher`, `cis_weap_hover_stap_cannon`, `cis_weap_inf_crackgrenade`, `cis_weap_inf_fusioncutter`, `cis_weap_inf_mine_dispenser`, `cis_weap_inf_mortar_launcher`, `cis_weap_inf_pistol`, `cis_weap_inf_powerup_dispenser`, `cis_weap_inf_remotedroid`, `cis_weap_inf_remotedroid_blaster`, `cis_weap_inf_remotedroid_destruct`, `cis_weap_inf_repeater`, `cis_weap_inf_rifle`, `cis_weap_inf_sniperrifle`, `cis_weap_inf_thermaldetonator`, `cis_weap_inf_torpedo_launcher`, `cis_weap_inf_wrist_blaster`, `cis_weap_inf_wrist_rocket`, `cis_weap_inf_wrist_shrapnel`, `cis_weap_lightsaber`, `cis_weap_tread_hailfire_missile`, `cis_weap_walk_droideka_shield`, `cis_weap_walk_spider_cannon`, `cis_weap_walk_spider_laser`

**Ordnances (24):** `cis_weap_fly_droidfighter_cannon_ord`, `cis_weap_fly_geofighter_cannon_ord`, `cis_weap_fly_maf_cannon_ord`, `cis_weap_fly_maf_laser_ord`, `cis_weap_fly_maf_torpedo_ord`, `cis_weap_hover_aat_cannon_ord`, `cis_weap_hover_aat_launcher_ord`, `cis_weap_hover_stap_cannon_ord`, `cis_weap_inf_crackgrenade_ord`, `cis_weap_inf_mortar_launcher_ord`, `cis_weap_inf_mortar_launcher_ord1`, `cis_weap_inf_orbital_attack_salvo_ord`, `cis_weap_inf_pistol_ord`, `cis_weap_inf_remotedroid_blaster_ord`, `cis_weap_inf_repeater_ord`, `cis_weap_inf_rifle_ord`, `cis_weap_inf_sniperrifle_ord`, `cis_weap_inf_thermaldetonator_ord`, `cis_weap_inf_torpedo_launcher_ord`, `cis_weap_inf_wrist_blaster_ord`, `cis_weap_inf_wrist_rocket_ord`, `cis_weap_tread_hailfire_missile_ord`, `cis_weap_walk_spider_cannon_ord`, `cis_weap_walk_spider_laser_ord`

**Explosions (25):** `cis_fly_droidfighter_exp`, `cis_fly_geofighter_exp`, `cis_hover_aat_exp`, `cis_hover_mtt_exp`, `cis_hover_stap_exp`, `cis_tread_hailfire_exp`, `cis_walk_spider_exp`, `cis_weap_fly_droidfighter_cannon_exp`, `cis_weap_fly_geofighter_cannon_exp`, `cis_weap_fly_maf_cannon_exp`, `cis_weap_fly_maf_torpedo_exp`, `cis_weap_hover_aat_cannon_exp`, `cis_weap_hover_aat_launcher_exp`, `cis_weap_hover_stap_cannon_exp`, `cis_weap_inf_crackgrenade_exp`, `cis_weap_inf_mortar_launcher_exp`, `cis_weap_inf_orbital_attack_salvo_exp`, `cis_weap_inf_remotedroid_exp2`, `cis_weap_inf_thermaldetonator_exp`, `cis_weap_inf_torpedo_launcher_exp`, `cis_weap_inf_wrist_rocket_exp`, `cis_weap_tread_hailfire_missile_exp`, `cis_weap_walk_spider_cannon_exp`, `com_inf_droid_exp`, `com_inf_droideka_exp`

## Side des: desert natives (Tuskens, Jawas) (SIDE\\des.lvl)

| Entity class | Base |
|---|---|
| `tat_inf_jawa` | soldier |
| `tat_inf_tuskenhunter` | soldier |
| `tat_inf_tuskenraider` | soldier |

**Weapons (3):** `tat_weap_inf_jawa_fusioncutter`, `tat_weap_inf_tuskenrifle`, `tat_weap_inf_tuskensniperrifle`

**Ordnances (2):** `tat_weap_inf_tuskenrifle_ord`, `tat_weap_inf_tuskensniperrifle_ord`

## Side ewk: Ewoks (SIDE\\ewk.lvl)

| Entity class | Base |
|---|---|
| `ewk_inf_repair` | soldier |
| `ewk_inf_scout` | soldier |
| `ewk_inf_trooper` | soldier |

**Weapons (3):** `ewk_weap_inf_rock`, `ewk_weap_inf_spear`, `ewk_weap_inf_tool`

**Ordnances (2):** `ewk_weap_inf_rock_ord`, `ewk_weap_inf_spear_ord`

## Side gar: Gamorreans (SIDE\\gar.lvl)

| Entity class | Base |
|---|---|
| `gar_inf_pilot` | soldier |
| `gar_inf_soldier` | soldier |
| `gar_inf_vanguard` | soldier |

**Weapons (5):** `gar_weap_inf_fusioncutter`, `gar_weap_inf_pistol`, `gar_weap_inf_rifle`, `gar_weap_inf_thermaldetonator`, `gar_weap_inf_torpedo_launcher`

**Ordnances (4):** `gar_weap_inf_pistol_ord`, `gar_weap_inf_rifle_ord`, `gar_weap_inf_thermaldetonator_ord`, `gar_weap_inf_torpedo_launcher_ord`

**Explosions (2):** `gar_weap_inf_thermaldetonator_exp`, `gar_weap_inf_torpedo_launcher_exp`

## Side geo: Geonosians (SIDE\\geo.lvl)

| Entity class | Base |
|---|---|
| `geo_inf_geonosian` | soldier |

**Weapons (1):** `geo_weap_inf_blunderbuss`

**Ordnances (1):** `geo_weap_inf_blunderbuss_ord`

## Side gun: Gungans (SIDE\\gun.lvl)

| Entity class | Base |
|---|---|
| `gun_inf_defender` | soldier |
| `gun_inf_rider` | soldier |
| `gun_inf_soldier` | soldier |
| `gun_walk_kaadu` | walker |

**Weapons (3):** `gun_weap_inf_fusioncutter`, `gun_weap_inf_haywiredetonator`, `gun_weap_inf_mine_dispenser`

**Ordnances (1):** `gun_weap_inf_haywiredetonator_ord`

**Explosions (1):** `gun_weap_inf_haywiredetonator_exp`

## Side imp: Galactic Empire (SIDE\\imp.lvl)

| Entity class | Base |
|---|---|
| `imp_walk_atat` | commandwalker |
| `imp_droid_probe` | droid |
| `imp_weap_inf_remotedroid_ord` | droid |
| `imp_fly_tiebomber` | flyer |
| `imp_fly_tiefighter` | flyer |
| `imp_fly_trooptrans` | flyer |
| `imp_hover_fightertank` | hover |
| `imp_hover_speederbike` | hover |
| `imp_inf_dark_trooper` | soldier |
| `imp_inf_dark_troopersnow` | soldier |
| `imp_inf_darthvader` | soldier |
| `imp_inf_pilotatat` | soldier |
| `imp_inf_pilotatst` | soldier |
| `imp_inf_pilottie` | soldier |
| `imp_inf_scout_trooper` | soldier |
| `imp_inf_scout_troopersnow` | soldier |
| `imp_inf_shock_trooper` | soldier |
| `imp_inf_shock_troopersnow` | soldier |
| `imp_inf_storm_trooper` | soldier |
| `imp_inf_storm_troopersnow` | soldier |
| `imp_walk_atst` | walker |
| `imp_walk_atst_jungle` | walker |
| `imp_walk_atst_snow` | walker |

**Weapons (27):** `imp_weap_droid_probe_blaster`, `imp_weap_fly_tiebomber_bomb`, `imp_weap_fly_tiebomber_ptorpedo`, `imp_weap_fly_tiefighter_cannon`, `imp_weap_hover_fightertank_cannon`, `imp_weap_hover_fightertank_laser`, `imp_weap_hover_fightertank_missile`, `imp_weap_hover_speederbike_cannon`, `imp_weap_inf_crackgrenade`, `imp_weap_inf_fusioncutter`, `imp_weap_inf_mine_dispenser`, `imp_weap_inf_mortar_launcher`, `imp_weap_inf_pistol`, `imp_weap_inf_powerup_dispenser`, `imp_weap_inf_remotedroid`, `imp_weap_inf_remotedroid_blaster`, `imp_weap_inf_remotedroid_destruct`, `imp_weap_inf_rifle`, `imp_weap_inf_shotgun`, `imp_weap_inf_sniperrifle`, `imp_weap_inf_thermaldetonator`, `imp_weap_inf_torpedo_launcher`, `imp_weap_lightsaber`, `imp_weap_walk_atat_cannon_chin`, `imp_weap_walk_atat_cannon_head`, `imp_weap_walk_atst_cannon_chin`, `imp_weap_walk_atst_cannon_head`

**Ordnances (23):** `imp_weap_droid_probe_blaster_ord`, `imp_weap_fly_tiebomber_bomb_ord`, `imp_weap_fly_tiebomber_ptorpedo_ord`, `imp_weap_fly_tiefighter_cannon_ord`, `imp_weap_hover_fightertank_cannon_ord`, `imp_weap_hover_fightertank_laser_ord`, `imp_weap_hover_fightertank_missile_ord`, `imp_weap_hover_speederbike_cannon_ord`, `imp_weap_inf_crackgrenade_ord`, `imp_weap_inf_mortar_launcher_ord`, `imp_weap_inf_mortar_launcher_ord1`, `imp_weap_inf_orbital_attack_salvo_ord`, `imp_weap_inf_pistol_ord`, `imp_weap_inf_remotedroid_blaster_ord`, `imp_weap_inf_rifle_ord`, `imp_weap_inf_shotgun_ord`, `imp_weap_inf_sniperrifle_ord`, `imp_weap_inf_thermaldetonator_ord`, `imp_weap_inf_torpedo_launcher_ord`, `imp_weap_walk_atat_cannon_chin_ord1`, `imp_weap_walk_atat_cannon_head_ord`, `imp_weap_walk_atst_cannon_chin1_ord`, `imp_weap_walk_atst_cannon_head_ord`

**Explosions (24):** `imp_droid_probe_exp`, `imp_fly_tiebomber_exp`, `imp_fly_tiefighter_exp`, `imp_fly_trooptrans_exp`, `imp_hover_fightertank_exp`, `imp_hover_speederbike_exp`, `imp_walk_atat_exp`, `imp_walk_atat_finalexp`, `imp_walk_atst_exp`, `imp_walk_atst_finalexp`, `imp_weap_fly_tiebomber_bomb_exp`, `imp_weap_fly_tiefighter_cannon_exp`, `imp_weap_hover_fightertank_cannon_exp`, `imp_weap_hover_fightertank_missile_exp`, `imp_weap_inf_crackgrenade_exp`, `imp_weap_inf_mortar_launcher_exp`, `imp_weap_inf_orbital_attack_salvo_exp`, `imp_weap_inf_remotedroid_exp2`, `imp_weap_inf_thermaldetonator_exp`, `imp_weap_inf_torpedo_launcher_exp`, `imp_weap_walk_atat_cannon_chin_exp4`, `imp_weap_walk_atat_cannon_head_exp`, `imp_weap_walk_atst_cannon_chin1_exp`, `imp_weap_walk_atst_cannon_head_exp`

## Side rep: Galactic Republic (SIDE\\rep.lvl)

| Entity class | Base |
|---|---|
| `rep_bldg_forwardcenter` | commandpost |
| `rep_walk_atte` | commandwalker |
| `rep_weap_inf_remotedroid_ord` | droid |
| `rep_fly_gunship` | flyer |
| `rep_fly_jedifighter` | flyer |
| `rep_hover_fightertank` | hover |
| `rep_hover_speederbike` | hover |
| `rep_inf_arc_trooper` | soldier |
| `rep_inf_clone_pilot` | soldier |
| `rep_inf_clone_sharpshooter` | soldier |
| `rep_inf_clone_trooper` | soldier |
| `rep_inf_jet_trooper` | soldier |
| `rep_inf_macewindu` | soldier |

**Weapons (30):** `rep_weap_fly_gunship_ball`, `rep_weap_fly_gunship_cannon`, `rep_weap_fly_gunship_missile`, `rep_weap_fly_gunship_wing`, `rep_weap_fly_jedifighter_cannon`, `rep_weap_fly_jedifighter_missile`, `rep_weap_hover_fightertank_cannon`, `rep_weap_hover_fightertank_laser`, `rep_weap_hover_fightertank_missile`, `rep_weap_hover_speederbike_cannon`, `rep_weap_inf_arccaster`, `rep_weap_inf_commando_pistol`, `rep_weap_inf_crackgrenade`, `rep_weap_inf_fusioncutter`, `rep_weap_inf_haywiredetonator`, `rep_weap_inf_mine_dispenser`, `rep_weap_inf_pistol`, `rep_weap_inf_powerup_dispenser`, `rep_weap_inf_remotedroid`, `rep_weap_inf_remotedroid_blaster`, `rep_weap_inf_remotedroid_destruct`, `rep_weap_inf_rifle`, `rep_weap_inf_rocket_launcher`, `rep_weap_inf_sniperrifle`, `rep_weap_inf_thermaldetonator`, `rep_weap_inf_torpedo_launcher`, `rep_weap_lightsaber`, `rep_weap_walk_atte_cannon`, `rep_weap_walk_atte_cannon_heavy`, `rep_weap_walk_atte_turretcannon`

**Ordnances (25):** `rep_weap_fly_gunship_ball_ord`, `rep_weap_fly_gunship_cannon_ord`, `rep_weap_fly_gunship_missile_ord`, `rep_weap_fly_gunship_wing_ord`, `rep_weap_fly_jedifighter_cannon_ord`, `rep_weap_fly_jedifighter_missile_ord`, `rep_weap_hover_fightertank_cannon_ord`, `rep_weap_hover_fightertank_laser_ord`, `rep_weap_hover_fightertank_missile_ord`, `rep_weap_hover_speederbike_cannon_ord`, `rep_weap_inf_arccaster_ord`, `rep_weap_inf_commando_pistol_ord`, `rep_weap_inf_crackgrenade_ord`, `rep_weap_inf_haywiredetonator_ord`, `rep_weap_inf_orbital_attack_salvo_ord`, `rep_weap_inf_pistol_ord`, `rep_weap_inf_remotedroid_blaster_ord`, `rep_weap_inf_rifle_ord`, `rep_weap_inf_rocket_launcher_ord`, `rep_weap_inf_sniperrifle_ord`, `rep_weap_inf_thermaldetonator_ord`, `rep_weap_inf_torpedo_launcher_ord`, `rep_weap_walk_atte_cannon_heavy_ord`, `rep_weap_walk_atte_cannon_ord`, `rep_weap_walk_atte_turretcannon_ord1`

**Explosions (23):** `rep_bldg_forwardcenter_exp`, `rep_fly_gunship_exp`, `rep_fly_jedifighter_exp`, `rep_hover_fightertank_exp`, `rep_hover_speederbike_exp`, `rep_walk_atte_exp`, `rep_weap_fly_gunship_cannon_exp`, `rep_weap_fly_gunship_missile_exp`, `rep_weap_fly_jedifighter_cannon_exp`, `rep_weap_fly_jedifighter_missile_exp`, `rep_weap_hover_fightertank_cannon_exp`, `rep_weap_hover_fightertank_missile_exp`, `rep_weap_hover_speederbike_cannon_exp`, `rep_weap_inf_crackgrenade_exp`, `rep_weap_inf_haywiredetonator_exp`, `rep_weap_inf_orbital_attack_salvo_exp`, `rep_weap_inf_remotedroid_exp2`, `rep_weap_inf_rocket_launcher_exp`, `rep_weap_inf_thermaldetonator_exp`, `rep_weap_inf_torpedo_launcher_exp`, `rep_weap_walk_atte_cannon_exp`, `rep_weap_walk_atte_cannon_heavy_exp`, `rep_weap_walk_atte_turretcannon_exp4`

## Side wok: Wookiees (SIDE\\wok.lvl)

| Entity class | Base |
|---|---|
| `wok_inf_mechanic` | soldier |
| `wok_inf_rocketeer` | soldier |
| `wok_inf_warrior` | soldier |

**Weapons (3):** `wok_weap_inf_bowcaster`, `wok_weap_inf_fusioncutter`, `wok_weap_inf_torpedo_launcher`

**Ordnances (3):** `wok_weap_inf_bowcaster_ord`, `wok_weap_inf_bowcaster_ord_high`, `wok_weap_inf_torpedo_launcher_ord`

**Explosions (1):** `wok_weap_inf_torpedo_launcher_exp`

## Map bes1

| Entity class | Base |
|---|---|
| `bes_bldg_AAA_turret` | armedbuilding |
| `bes1_prop_cloud` | dusteffect |
| `bes_fly_cloudcar` | flyer |
| `bluelight` | Light |
| `bes1_bldg_central_hub` | prop |
| `bes1_bldg_console_a` | prop |
| `bes1_bldg_console_b` | prop |
| `bes1_bldg_gas_cell` | prop |
| `bes1_bldg_gas_cell_med` | prop |
| `bes1_bldg_gas_cell_sml` | prop |
| `bes1_bldg_gas_platform_base` | prop |
| `bes1_bldg_main02` | prop |
| `bes1_bldg_platform_lrg` | prop |
| `bes1_bldg_platform_med` | prop |
| `bes1_bldg_ramp_32` | prop |
| `bes1_bldg_tunnel` | prop |
| `bes1_bldg_vane` | prop |
| `bes1_bldg_walkway_16` | prop |

**Weapons (3):** `bes_weap_cloudcar_miss`, `bes_weap_fly_cloudcar_cannon`, `kam_weap_bldg_AAA_turret_cannon`

**Ordnances (3):** `bes_weap_cloudcar_miss_ord`, `bes_weap_fly_cloudcar_cannon_ord`, `kam_weap_bldg_AAA_turret_cannon_ord`

**Explosions (5):** `bes_bldg_AAA_turret_exp`, `bes_fly_cloudcar_exp`, `bes_weap_cloudcar_miss_exp`, `bes_weap_fly_cloudcar_cannon_exp`, `kam_weap_bldg_AAA_turret_cannon_exp`

## Map bes2

| Entity class | Base |
|---|---|
| `bes2_carbon_forklift` | animatedprop |
| `bes2_bldg_16M_outerwall` | prop |
| `bes2_bldg_a_bot1` | prop |
| `bes2_bldg_a_bot2` | prop |
| `bes2_bldg_a_top1` | prop |
| `bes2_bldg_a_top2` | prop |
| `bes2_bldg_b_bot2` | prop |
| `bes2_bldg_b_top1` | prop |
| `bes2_bldg_b_top2` | prop |
| `bes2_bldg_b_top3` | prop |
| `bes2_bldg_bars` | prop |
| `bes2_bldg_base` | prop |
| `bes2_bldg_c_bot1` | prop |
| `bes2_bldg_c_bot2` | prop |
| `bes2_bldg_c_mid1` | prop |
| `bes2_bldg_c_mid2` | prop |
| `bes2_bldg_c_mid_detail` | prop |
| `bes2_bldg_c_top` | prop |
| `bes2_bldg_carbon_upper_dais` | prop |
| `bes2_bldg_chamber_exit` | prop |
| `bes2_bldg_clock_tower` | prop |
| `bes2_bldg_court1` | prop |
| `bes2_bldg_courtyard_bench` | prop |
| `bes2_bldg_courtyard_fountain` | prop |
| `bes2_bldg_courtyard_overlook` | prop |
| `bes2_bldg_d_landing_station` | prop |
| `bes2_bldg_d_landingzone` | prop |
| `bes2_bldg_hospital` | prop |
| `bes2_bldg_hotel` | prop |
| `bes2_bldg_jail` | prop |
| `bes2_bldg_large_tower` | prop |
| `bes2_bldg_long_skyway` | prop |
| `bes2_bldg_mall` | prop |
| `bes2_bldg_midi_skyway` | prop |
| `bes2_bldg_skyway` | prop |
| `bes2_bldg_skyway_45` | prop |
| `bes2_bldg_skyway_ramp` | prop |
| `bes2_bldg_skyway_ramp2` | prop |
| `bes2_bldg_skyway_T` | prop |
| `bes2_bldg_skywaysupport` | prop |
| `bes2_bldg_square_bot1` | prop |
| `bes2_bldg_square_bot2` | prop |
| `bes2_bldg_square_top1` | prop |
| `bes2_bldg_street_lamp` | prop |

## Map end1

| Entity class | Base |
|---|---|
| `end_bldg_bunker_controlroom` | building |
| `end_bldg_bunker_corridor` | building |
| `end_bldg_hut_01` | building |
| `end_bldg_bunker_controlpanel` | commandpost |
| `end_prop_godray` | godray |
| `end_prop_godraycluster` | godray |
| `end_prop_grass` | grasspatch |
| `com_holo_controlzone_small` | hologram |
| `greenlight` | Light |
| `redlight` | Light |
| `whitelight` | Light |
| `end_bldg_bunker` | prop |
| `end_bldg_bunker_generator` | prop |
| `end_bldg_ewok_fence_3` | prop |
| `end_bldg_ewok_platform` | prop |
| `end_bldg_ewok_ramp_26` | prop |
| `end_bldg_ewok_ramp_8` | prop |
| `end_bldg_ewok_walkway_16` | prop |
| `end_prop_boulder` | prop |
| `end_prop_ewok_fire` | prop |
| `end_prop_rocks` | prop |
| `end_prop_torch` | prop |
| `end_prop_tree01` | prop |
| `end_prop_tree02` | prop |
| `end_prop_tree04` | prop |
| `end_prop_treebill` | prop |
| `end_prop_treeclump01` | prop |
| `end_prop_trunk02` | prop |
| `end_prop_trunk03` | prop |
| `end_prop_trunk04` | prop |
| `end_prop_trunk05` | prop |
| `end_weap_treesmash` | trap |

## Map geo1

| Entity class | Base |
|---|---|
| `geo_bldg_geoturret` | armedbuilding |
| `geo_bldg_technounion_cp` | commandpost |
| `geo_prop_dust` | dusteffect |
| `geo_bldg_godray` | godray |
| `geo_prop_godray` | godray |
| `geo_prop_pebble` | grasspatch |
| `geolight` | Light |
| `geo_bldg_bunker` | prop |
| `geo_bldg_greatspire_hangar` | prop |
| `geo_bldg_greatspire_hq` | prop |
| `geo_bldg_stonespire_5` | prop |
| `geo_bldg_technounion_hull` | prop |
| `geo_bldg_war_room` | prop |
| `geo_prop_cliff_stones_1` | prop |
| `geo_prop_cliff_stones_2` | prop |
| `geo_prop_death_star` | prop |
| `geo_prop_rock_bunker` | prop |
| `geo_prop_war_room_table` | prop |

**Weapons (1):** `geo_weap_bldg_geoturret`

**Ordnances (1):** `geo_weap_bldg_geoturret_ord`

**Explosions (1):** `geo_bldg_technounion_exp`

## Map hot1

| Entity class | Base |
|---|---|
| `hoth_bldg_dish_turret` | armedbuilding |
| `hoth_bldg_hoth_turret` | armedbuilding |
| `HOTH_bldg_command_center` | building |
| `HOTH_prop_lights_hanging` | building |
| `hoth_bldg_shieldgenerator` | commandpost |
| `hoth_prop_dust` | dusteffect |
| `hoth_prop_mist` | dusteffect |
| `hothlight` | Light |
| `hothlight2` | Light |
| `hothlight3` | Light |
| `HOTH_bldg_3way_natural` | prop |
| `HOTH_bldg_bunker` | prop |
| `hoth_bldg_chasm` | prop |
| `HOTH_bldg_corner_natural` | prop |
| `HOTH_bldg_corridor_natural` | prop |
| `HOTH_bldg_hangar_center` | prop |
| `HOTH_bldg_hangar_entry` | prop |
| `HOTH_bldg_large_hangars` | prop |
| `HOTH_bldg_small_chamber_natural` | prop |
| `HOTH_bldg_tunnel_exit` | prop |
| `HOTH_prop_bridge_long` | prop |
| `HOTH_prop_bridge_short` | prop |
| `hoth_prop_collapse` | prop |
| `HOTH_prop_command_console_A` | prop |
| `HOTH_prop_command_console_C` | prop |
| `HOTH_prop_command_mainframe` | prop |
| `HOTH_prop_crate_large` | prop |
| `hoth_prop_floor_light` | prop |
| `HOTH_prop_generator` | prop |
| `HOTH_Prop_hangar_bridge` | prop |
| `hoth_prop_hangar_floor_lights` | prop |
| `HOTH_prop_hangar_lift_platform` | prop |
| `HOTH_prop_millenium_falcon` | prop |
| `HOTH_prop_millenium_falcon_gear` | prop |
| `HOTH_prop_overhead_cable` | prop |
| `HOTH_prop_power_cable` | prop |
| `HOTH_prop_rafter` | prop |
| `HOTH_prop_small_power_generator` | prop |
| `HOTH_prop_trench_short` | prop |
| `HOTH_prop_trench_turrets` | prop |
| `hot_rum_caves` | rumbleeffect |

**Weapons (2):** `hoth_weap_bldg_dishturret_cannon`, `hoth_weap_bldg_hothturret_cannon`

**Ordnances (2):** `hoth_weap_bldg_dishturret_cannon_ord`, `hoth_weap_bldg_hothturret_cannon_ord`

**Explosions (6):** `hoth_bldg_dish_turret_exp`, `hoth_bldg_hoth_turret_exp`, `hoth_weap_bldg_dishturret_cannon_exp1`, `hoth_weap_bldg_dishturret_cannon_exp2`, `hoth_weap_bldg_dishturret_cannon_exp3`, `hoth_weap_bldg_dishturret_cannon_exp4`

## Map kam1

| Entity class | Base |
|---|---|
| `kam_bldg_bunker1` | building |
| `kam_bldg_pod1` | building |
| `kam1_prop_mist` | dusteffect |
| `kamlight` | Light |
| `kamlight_blue` | Light |
| `kam_bldg_AAA_bridge` | prop |
| `kam_bldg_bridge1` | prop |
| `kam_bldg_landplatform1` | prop |
| `kam_bldg_mushplatform1` | prop |
| `kam_bldg_mushplatform2` | prop |
| `kam_bldg_mushplatform3` | prop |
| `kam_bldg_mushplatform_interior` | prop |
| `kam_bldg_ramp1` | prop |
| `kam_bldg_tower1` | prop |
| `kam_bldg_tower2` | prop |
| `kam_prop_crate` | prop |
| `kam_prop_pillar` | prop |
| `kam_prop_pillar2` | prop |

## Map kas1

| Entity class | Base |
|---|---|
| `kas1_bldg_bonfire` | building |
| `kas1_bldg_hut_round` | building |
| `Kas1_fireflies` | building |
| `Kas1_firelight` | building |
| `kas_prop_mist` | building |
| `kas_prop_grass` | grasspatch |
| `kas_prop_reeds` | grasspatch |
| `bonefirelight` | Light |
| `kas1_bldg_hut_1` | prop |
| `kas1_bldg_hut_grand` | prop |
| `kas1_bldg_hut_L` | prop |
| `kas1_prop_bamboo1` | prop |
| `kas1_prop_bamboo2` | prop |
| `kas1_prop_bamboo3` | prop |
| `kas1_prop_bamboo4` | prop |
| `kas1_prop_bamboo5` | prop |
| `kas1_prop_dock` | prop |
| `kas1_prop_dock2` | prop |
| `kas1_prop_dock3` | prop |
| `kas1_prop_floor_1` | prop |
| `kas1_prop_sea_rock` | prop |
| `kas1_prop_stairs` | prop |
| `kas1_prop_torch` | prop |
| `kas1_prop_wookiee_awning1` | prop |
| `kas2_bldg_log_bunker2` | prop |

## Map kas2

| Entity class | Base |
|---|---|
| `kas2_bldg_hut_round` | building |
| `kas_prop_grass_tall` | grasspatch |
| `kas2_bldg_barrier_stairs` | prop |
| `kas2_bldg_bridge_1` | prop |
| `kas2_bldg_dock_1` | prop |
| `kas2_bldg_dock_ender_left` | prop |
| `kas2_bldg_dock_ender_right` | prop |
| `kas2_bldg_dock_stairs` | prop |
| `kas2_bldg_hut_base_low` | prop |
| `kas2_bldg_hut_square` | prop |
| `kas2_bldg_pier` | prop |
| `kas2_bldg_platform_1.msh` | prop |
| `kas2_bldg_platform_roof.msh` | prop |
| `kas2_bldg_walkway` | prop |
| `kas2_prop_tech_pillar_1` | prop |
| `kas2_prop_tech_pillar_3` | prop |
| `kas_prop_treebill` | prop |

## Map nab1

| Entity class | Base |
|---|---|
| `nab1_grass` | grasspatch |
| `nab1_grass_close` | grasspatch |
| `nab1_prop_grass_tall` | grasspatch |
| `nab_prop_leafpatch` | leafpatch |
| `nab1_prop_gunganhead` | prop |
| `nab1_prop_gunganhead_bunker` | prop |
| `nab1_prop_ruins1` | prop |
| `nab1_prop_ruins_column1` | prop |
| `nab1_prop_ruins_column2` | prop |
| `nab1_prop_ruins_column3` | prop |
| `nab_prop_trees2` | prop |

## Map nab2

| Entity class | Base |
|---|---|
| `nab_prop_flowers` | grasspatch |
| `nab2_prop_leafpatch` | leafpatch |
| `nab2_prop_leafpatch_tall` | leafpatch |
| `nab2_prop_vine1` | leafpatch |
| `nab2_prop_vine2` | leafpatch |
| `nab2_bldg_arch` | prop |
| `nab2_bldg_b_03` | prop |
| `nab2_bldg_b_04` | prop |
| `nab2_bldg_b_05` | prop |
| `nab2_bldg_b_19` | prop |
| `nab2_bldg_b_31` | prop |
| `nab2_bldg_b_32` | prop |
| `nab2_bldg_b_33` | prop |
| `nab2_bldg_b_tower_34` | prop |
| `nab2_bldg_balcony` | prop |
| `nab2_bldg_billboards` | prop |
| `nab2_bldg_canal_home` | prop |
| `nab2_bldg_canal_wall` | prop |
| `nab2_bldg_columnade_section` | prop |
| `nab2_bldg_columnade_tower` | prop |
| `nab2_bldg_fence_01` | prop |
| `nab2_bldg_gate` | prop |
| `nab2_bldg_i_20` | prop |
| `nab2_bldg_palace` | prop |
| `nab2_bldg_palaceR_01` | prop |
| `nab2_bldg_palaceR_02` | prop |
| `nab2_bldg_palaceR_03` | prop |
| `nab2_bldg_rot` | prop |
| `nab2_bldg_rot_floor` | prop |
| `nab2_bldg_rot_reflection` | prop |
| `nab2_bldg_rot_wallout` | prop |
| `nab2_bldg_rotunda_bridge` | prop |
| `nab2_bldg_rotunda_corner_left` | prop |
| `nab2_bldg_rotunda_corner_right` | prop |
| `nab2_bldg_rotunda_footbridge` | prop |
| `nab2_bldg_rotunda_stair` | prop |
| `nab2_prop_bench` | prop |
| `nab2_prop_door` | prop |
| `nab2_prop_fountain` | prop |
| `nab2_prop_I_planter` | prop |
| `nab2_prop_L_planter` | prop |
| `nab2_prop_lampost1` | prop |
| `nab2_prop_leaftree` | prop |
| `nab2_prop_leaftree_tall` | prop |
| `nab2_prop_pillar` | prop |
| `nab2_prop_treebill` | prop |
| `nab2_prop_w_planter` | prop |
| `nab2_prop_wall` | prop |

## Map rhn1

| Entity class | Base |
|---|---|
| `Rhn1_bldg_basebrick_02` | prop |
| `Rhn1_bldg_brokencorner` | prop |
| `Rhn1_bldg_brokencorner_1` | prop |
| `Rhn1_bldg_brokenfront` | prop |
| `Rhn1_bldg_brokenfront_1` | prop |
| `Rhn1_bldg_citadel_01` | prop |
| `Rhn1_bldg_citadel_01a` | prop |
| `Rhn1_bldg_citadel_02` | prop |
| `Rhn1_bldg_citadel_02a` | prop |
| `Rhn1_bldg_citadel_03` | prop |
| `Rhn1_bldg_citadel_03a` | prop |
| `Rhn1_bldg_citadel_08` | prop |
| `Rhn1_bldg_citadel_a` | prop |
| `Rhn1_bldg_citadel_b` | prop |
| `Rhn1_bldg_citadel_c` | prop |
| `Rhn1_bldg_citadel_d` | prop |
| `Rhn1_bldg_citadel_e` | prop |
| `Rhn1_bldg_citadel_f` | prop |
| `Rhn1_bldg_citadel_g` | prop |
| `Rhn1_bldg_citadel_h` | prop |
| `Rhn1_bldg_fortified_tower_f` | prop |
| `Rhn1_bldg_Fortress_02` | prop |
| `Rhn1_bldg_Fortress_04` | prop |
| `Rhn1_bldg_Fortress_08` | prop |
| `Rhn1_bldg_Fortress_09` | prop |
| `Rhn1_bldg_lighthouse_backwall` | prop |
| `Rhn1_bldg_lighthouse_front` | prop |
| `Rhn1_bldg_overlook` | prop |
| `Rhn1_bldg_tower` | prop |
| `Rhn1_prop_breakwall_post_1` | prop |
| `Rhn1_prop_breakwall_post_2` | prop |
| `Rhn1_prop_breakwall_post_3` | prop |
| `Rhn1_prop_breakwall_post_main` | prop |
| `Rhn1_prop_dock_02` | prop |
| `Rhn1_prop_dock_04` | prop |
| `Rhn1_prop_dock_05` | prop |
| `Rhn1_prop_dock_06` | prop |
| `Rhn1_prop_dock_08` | prop |
| `Rhn1_prop_ruin_area` | prop |
| `Rhn1_prop_stairs` | prop |
| `Rhn1_prop_stairwall` | prop |
| `rhn1_prop_tunnel_entrance` | prop |
| `rhn1_prop_tunnel_entrance_2` | prop |
| `Rhn1_prop_tunnel_height` | prop |
| `Rhn1_prop_tunnel_special_01` | prop |
| `Rhn1_prop_tunnel_stalactite_2` | prop |
| `Rhn1_prop_tunnel_stalactite_5` | prop |
| `Rhn1_prop_tunnel_straight_5` | prop |
| `Rhn1_prop_tunnel_straight_6` | prop |
| `rhn1_prop_tunnel_t` | prop |
| `rhn1_prop_tunnel_turn` | prop |
| `Rhn_bldg_4x8` | prop |
| `Rhn_bldg_basebrick_2` | prop |
| `Rhn_bldg_floor_tile_f48` | prop |
| `Rhn_bldg_wall_ruin_debris3` | prop |
| `Rhn_bldg_wall_ruin_debris4` | prop |
| `Rhn_bldg_wall_ruin_debris5` | prop |

## Map rhn2

| Entity class | Base |
|---|---|
| `Rhn_bldg_ruin_light_coals` | building |
| `Rhn_bldg_ruin_light_coals_amber` | building |
| `Rhn2_prop_cloud` | dusteffect |
| `Rhnamber` | Light |
| `Rhnlight` | Light |
| `Rhn_bldg_basebrick_1` | prop |
| `Rhn_bldg_basebrick_3` | prop |
| `Rhn_bldg_basebrick_4` | prop |
| `Rhn_bldg_basebrick_5` | prop |
| `Rhn_bldg_bridge` | prop |
| `Rhn_bldg_broken_corner` | prop |
| `Rhn_bldg_broken_corner1` | prop |
| `Rhn_bldg_broken_front` | prop |
| `Rhn_bldg_broken_front1` | prop |
| `Rhn_bldg_catacombs_wall` | prop |
| `Rhn_bldg_ceiling_tile` | prop |
| `Rhn_bldg_coffin` | prop |
| `Rhn_bldg_coffin_shadowvolume` | prop |
| `Rhn_bldg_damagedwall_01` | prop |
| `Rhn_bldg_floor_tile` | prop |
| `Rhn_bldg_floor_tile4` | prop |
| `Rhn_bldg_floor_tile_f` | prop |
| `Rhn_bldg_floor_tile_f24` | prop |
| `Rhn_bldg_floor_tile_f4` | prop |
| `Rhn_bldg_floor_tile_top` | prop |
| `Rhn_bldg_grandfacade` | prop |
| `Rhn_bldg_lego_1` | prop |
| `Rhn_bldg_lego_2` | prop |
| `Rhn_bldg_lego_tunnel` | prop |
| `Rhn_bldg_look_out` | prop |
| `Rhn_bldg_look_out2` | prop |
| `Rhn_bldg_Obelisk` | prop |
| `Rhn_bldg_observatory_main` | prop |
| `Rhn_bldg_ruin_01` | prop |
| `Rhn_bldg_ruin_13` | prop |
| `Rhn_bldg_ruin_14` | prop |
| `Rhn_bldg_ruin_4way` | prop |
| `Rhn_bldg_ruin_buttress` | prop |
| `Rhn_bldg_ruin_Cathedral_1` | prop |
| `Rhn_bldg_ruin_Cathedral_2` | prop |
| `Rhn_bldg_ruin_Cathedral_3` | prop |
| `Rhn_bldg_ruin_Cathedral_entrence` | prop |
| `Rhn_bldg_ruin_Cathedral_L` | prop |
| `Rhn_bldg_ruin_Cathedral_wall` | prop |
| `Rhn_bldg_ruin_Cathedral_window` | prop |
| `Rhn_bldg_ruin_light` | prop |
| `Rhn_bldg_ruin_pillar` | prop |
| `Rhn_bldg_ruin_Rotunda` | prop |
| `Rhn_bldg_ruin_Rotunda_ceiling` | prop |
| `Rhn_bldg_ruin_Rotunda_upper` | prop |
| `Rhn_bldg_ruin_stairs` | prop |
| `Rhn_bldg_ruin_stairs2` | prop |
| `Rhn_bldg_ruin_wallshort` | prop |
| `Rhn_bldg_statue_alcove` | prop |
| `Rhn_bldg_tower` | prop |
| `Rhn_bldg_wall_16x16_tile` | prop |
| `Rhn_bldg_wall_8x16_floor` | prop |
| `Rhn_bldg_wall_8x16_tile` | prop |
| `Rhn_bldg_wall_8x24_tile` | prop |
| `Rhn_bldg_wall_facade11` | prop |
| `Rhn_bldg_wall_facade14` | prop |
| `Rhn_bldg_wall_facade15` | prop |
| `Rhn_bldg_wall_facade17` | prop |
| `Rhn_bldg_wall_facade18` | prop |
| `Rhn_bldg_wall_facade19` | prop |
| `Rhn_bldg_wall_facade23` | prop |
| `Rhn_bldg_wall_facade24` | prop |
| `Rhn_bldg_wall_facade25` | prop |
| `Rhn_bldg_wall_facade_pillar_h2` | prop |
| `Rhn_bldg_wall_facade_pillar_h3a` | prop |
| `Rhn_bldg_wall_facade_pillar_h3b` | prop |
| `Rhn_bldg_wall_facade_pillar_l` | prop |
| `Rhn_bldg_wall_facade_pillar_l1` | prop |
| `Rhn_bldg_wall_facade_pillar_o` | prop |
| `Rhn_bldg_wall_ruin_1a` | prop |
| `Rhn_bldg_wall_ruin_1b` | prop |
| `Rhn_bldg_wall_ruin_1c` | prop |
| `Rhn_bldg_wall_ruin_1d` | prop |
| `Rhn_bldg_wall_ruin_1e` | prop |
| `Rhn_bldg_wall_ruin_4a` | prop |
| `Rhn_bldg_wall_ruin_4b` | prop |
| `Rhn_bldg_wall_ruin_4c` | prop |
| `Rhn_bldg_wall_ruin_4d` | prop |
| `Rhn_bldg_wall_ruin_debris` | prop |
| `Rhn_bldg_wall_ruin_debris2` | prop |
| `Rhn_bldg_wall_ruin_post` | prop |
| `rhn_bridge_new` | prop |
| `Rhn_prop_ceiling_light` | prop |
| `Rhn_prop_snowdrift` | prop |
| `rhn_prop_statue` | prop |
| `Rhn_ruin_damagetile_02` | prop |
| `Rhn_ruin_interiorstairs` | prop |
| `Rhn_trim` | prop |

## Map tat1

| Entity class | Base |
|---|---|
| `tat1_bldg_sarlacctentacle` | animatedprop |
| `tat1_bldg_crawler` | building |
| `tat1_bldg_moisturefarm` | building |
| `tat1_bldg_tent01` | building |
| `tat1_bldg_tent03` | building |
| `tat_prop_evaporator` | building |
| `tat_bldg_tuskanspawn` | commandpost |
| `tat_prop_dust` | dusteffect |
| `tat_hover_skiff` | hover |
| `yellowlight_nocone` | Light |
| `tat1_bldg_arch2` | prop |
| `tat1_bldg_pillar2` | prop |
| `tat1_bldg_platform_tank` | prop |
| `tat1_bldg_rock_boulder` | prop |
| `tat1_bldg_rock_rubble` | prop |
| `tat1_bldg_rock_rubble_pillar` | prop |
| `tat1_bldg_rock_rubble_pillar3` | prop |
| `tat1_bldg_rock_rubble_pillar4` | prop |
| `tat1_bldg_rockpointybig` | prop |
| `tat1_bldg_rocksharpbig` | prop |
| `tat1_bldg_sarlaccpit` | prop |
| `tat1_prop_droid_rubbish0` | prop |
| `tat1_prop_droid_rubbish1` | prop |
| `tat1_prop_droid_rubbish2` | prop |
| `tat2_prop_prop1` | prop |
| `tat2_prop_prop3` | prop |
| `tat2_prop_prop4` | prop |
| `tat_prop_tuskbarrier` | prop |
| `tat_prop_tuskcampfire` | prop |

**Explosions (1):** `tat_hover_skiff_exp`

## Map tat2

| Entity class | Base |
|---|---|
| `tat_bldg_barge_turret` | armedbuilding |
| `tat2_bldg_cantina` | building |
| `tat2_bldg_arch1` | prop |
| `tat2_bldg_billboard1` | prop |
| `tat2_bldg_billboard2` | prop |
| `tat2_bldg_billboard3` | prop |
| `tat2_bldg_billboard4` | prop |
| `tat2_bldg_billboard5` | prop |
| `tat2_bldg_billboard_clump` | prop |
| `tat2_bldg_billboard_clump2` | prop |
| `tat2_bldg_billboard_clump3` | prop |
| `tat2_bldg_crashed_spaceship` | prop |
| `tat2_bldg_dome1` | prop |
| `tat2_bldg_dome2` | prop |
| `tat2_bldg_dome3` | prop |
| `tat2_bldg_entry1` | prop |
| `tat2_bldg_entry2` | prop |
| `tat2_bldg_fourways` | prop |
| `tat2_bldg_gate` | prop |
| `tat2_bldg_jawa_junky` | prop |
| `tat2_bldg_large1` | prop |
| `tat2_bldg_large_dockingbay` | prop |
| `tat2_bldg_medium1` | prop |
| `tat2_bldg_shop1` | prop |
| `tat2_bldg_small1` | prop |
| `tat2_bldg_small2` | prop |
| `tat2_bldg_small3` | prop |
| `tat2_bldg_stair1` | prop |
| `tat2_bldg_tent1` | prop |
| `tat2_bldg_tower1` | prop |
| `tat2_bldg_tower2` | prop |
| `tat2_bldg_tower3` | prop |
| `tat2_bldg_tower4` | prop |
| `tat2_bldg_tower_dome1` | prop |
| `tat2_bldg_two_stories1` | prop |
| `tat2_bldg_wall01` | prop |
| `tat2_bldg_wall_40M` | prop |
| `tat2_bldg_wall_4M` | prop |
| `tat2_bldg_wall_column` | prop |
| `tat2_prop_prop2` | prop |
| `tat_bldg_barge` | prop |

## Map yav1

| Entity class | Base |
|---|---|
| `yav_bldg_tower_turret` | armedbuilding |
| `yav_bldg_aquaduct` | building |
| `yav_bldg_controlroom` | building |
| `yav_bldg_greattemple` | building |
| `yav_bldg_greattemple_interior` | building |
| `yav_bldg_minitemple` | building |
| `yav_prop_mist` | dusteffect |
| `yav_prop_godray` | godray |
| `yav_prop_godraycluster` | godray |
| `yav_prop_grass` | grasspatch |
| `yav_prop_grass_tall` | grasspatch |
| `yav_prop_bush` | leafpatch |
| `yav_prop_bush2` | leafpatch |
| `yav_prop_leafpatch` | leafpatch |
| `yav_prop_leafpatch2` | leafpatch |
| `yav_bldg_bazaar` | prop |
| `yav_bldg_column` | prop |
| `yav_bldg_greattemple_contents` | prop |
| `yav_bldg_ruins_bldgpiece1` | prop |
| `yav_bldg_ruins_bldgpiece2` | prop |
| `yav_bldg_ruins_bldgpiece3` | prop |
| `yav_bldg_ruins_column1` | prop |
| `yav_bldg_ruins_column2` | prop |
| `yav_bldg_ruins_reflectionpool` | prop |
| `yav_bldg_ruins_wall1` | prop |
| `yav_bldg_ruins_wall2` | prop |
| `yav_bldg_stairway` | prop |
| `yav_prop_leaftree` | prop |
| `yav_prop_leaftree2` | prop |
| `yav_prop_leaftree3` | prop |
| `yav_prop_log` | prop |
| `yav_prop_stump` | prop |
| `yav_prop_treebillboard` | prop |
| `yav_prop_Waterfall` | prop |

**Weapons (1):** `yav_weap_bldg_tower_minigun`

**Ordnances (1):** `yav_weap_bldg_tower_minigun_ord`

**Explosions (1):** `yav_bldg_tower_turret_exp`

## Map yav2

| Entity class | Base |
|---|---|
| `yav2_bldg_Arch` | prop |
| `yav2_bldg_Arch_stairs` | prop |
| `yav2_bldg_arena_straight_1` | prop |
| `yav2_bldg_arena_straight_2` | prop |
| `yav2_bldg_big` | prop |
| `yav2_bldg_column` | prop |
| `yav2_bldg_door_ruin_8` | prop |
| `yav2_bldg_floor` | prop |
| `yav2_bldg_medium` | prop |
| `yav2_bldg_steps` | prop |
| `yav2_bldg_Temple` | prop |
| `yav2_bldg_wall` | prop |
| `yav2_bldg_wall_ruin_24` | prop |
| `yav2_bldg_window_ruin_16` | prop |
| `yav2_prop_hellbush` | prop |

