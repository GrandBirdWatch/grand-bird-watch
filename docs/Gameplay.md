# Common Kingfisher in Grand Bird Watch

[Installation](../README.md) · [Developer guide](Development.md)

## Behavior

All new kingfishers start at 1x, including ambient birds, manual spawns
and Test Fishing birds. Enable **更多翠鸟工具** and use **切换十倍大小**
to enlarge new birds for inspection. Existing birds retain their size.
The plugin restores the original scale on unload. Fish size varies from
50% to 110% relative to the bird's scale at the start of the hunt.
A fishing test clears all manual birds and creates a fresh one at a visible perch.
It flies to nearby water, dives and returns to its original
perch. It stays there until Stop Test. The Prey row distinguishes
the spawned prop from a fish moved to the target grip position.
Single-player GTA VI 1.0.2.1 with VISE 0.9.5 or later and vise-vfs. The plugin
adds `crb_kingfisher_m_00` to the shared small-bird pool and retains the
12 original entries. Male and female outfits share a short-neck rig and
use different lower-bill textures. Blue highlights are baked into the albedo.
During daylight flight a small blue fill light follows the spine and wing
roots. Its strength varies with viewing angle and banking. This simulates
extra sheen without changing the underlying shader or texture store.

The population registry needs a separate definition for `0xAB3FFDFF`.
In 0.6.26 the game counted 13 small birds but returned zero for index 12.
When this key is missing, a version-checked VISE hook supplies a copy of the
house sparrow definition with an independent key and kingfisher model.
Existing definitions always take priority. The plugin verifies index 12
through the native model query before adding any heron entries.

The plugin adds the same kingfisher entry to nine live heron, egret and glossy ibis pools
on the game script thread. It retains each original member and weight.
Only future ambient selections are affected. Unload restores the directory
entries still owned by this plugin. Published copies stay valid until process
exit for outstanding readers (about 10 KiB per full reload).

Under **更多翠鸟工具**, **鸟类种群** shows **10 / 10 verified** after the
game's population queries return the expected counts and kingfisher model.
Missing data or a conflicting pool blocks installation. Check **野生翠鸟（120 米）** separately for birds actually present. Try watching the shoreline
25–40 m from `X -1001.76, Y 1794.48`, where the map references an egret pool.
Scene eligibility and random selection can still prevent a sighting.

### Refresh Nearby Birds

In **Grand Bird Watch**, press **刷新附近野生鸟** to refresh all live
ambient birds within 120 m of the player, including wild kingfishers. The
plugin skips mission, replay, tool and attached birds and tracks its own
manual spawns separately. It requests removal on the script thread and
calls the native population system after 300 ms and again after 4.5 s.
The engine selects species using its normal pools, including the installed
kingfisher weights. Site availability, visibility and population budgets
still apply. A refresh may produce zero kingfishers.

**野生鸟刷新** shows one total for the current refresh, such as **2 KF / Done**.
Each new wild kingfisher observed during a scan or successfully created by
a refresh task counts once, even if it leaves. A bird flying into the area
can count. Manual spawns, fishing tests and later ambient draws are excluded.
Scans end after eight seconds or early if you leave the area or free roam.
The result includes pending refresh tasks once they succeed and resets on
the next refresh. Use **查找翠鸟一次（120 米）** separately for a marker.

### Wild KF (120 m)

**查找翠鸟一次（120 米）** and **查找一次（120 米）** are off by default. Each click takes
one snapshot. The HUD follows only that bird for up to 60 seconds. Losing it,
switching species or reaching the time limit stops tracking. Spawns and
refreshes never start Find. Daytime fishing uses a separate 43 m discovery
check every 4.5 seconds when stationary. It pauses during previews.

**More Tools → Auto Perch Scan** defaults to **Off**. Native population
spawns and manual **刷新附近野生鸟** remain active. Turn it on to
scan native shoreline perches within 120 m every 4.5 seconds. It considers elevated sites first, checks
for free, dry footing and keeps a 6 m buffer around the player. Wild birds
can spawn outside the camera view. A successful draw places a kingfisher
on the selected perch facing mapped water. If no site qualifies, the
controller skips that area. **地图显示全部生成点** visibility only affects markers.

The controller draws once per area with 28 m spacing. An existing wild
kingfisher suppresses nearby draws. The area becomes eligible again after
20 seconds outside the scan or on **刷新附近野生鸟**. The nearest
supported wader within 35 m determines the pool. Without one, the controller
uses the seven-entry mixed wetland pool. A live waterbird is optional.

**野生翠鸟出现频率** defaults to **3x**. Left and right adjust the next draw.
The chance is the multiplier divided by the verified pool size, capped
at 100%. The engine's own population weights and manual spawns are unchanged.

| Nearest waterbird | 1x | 3x default |
| --- | ---: | ---: |
| Great egret, glossy ibis, great blue or tricolored heron | 50% | 100% |
| White ibis | 25% | 75% |
| Spoonbill, wood stork or no nearby wader | 14.3% | 42.9% |

**7x** wins every eligible draw. A win queues a task. **野生鸟刷新**
counts confirmed birds for the current refresh. **野生翠鸟（120 米）** shows
the last requested count and distance. When an undisturbed mod bird
flies 12 m from its feeding area the game receives a low flight target
over that water. A frightened bird can still leave the area.

### Native shoreline perches

The build reads the local 1.0.2.1 scenario regions, water quads and terrain
height maps. Of 32,694 distinct native `Animal_*_perched` locations, 7,946
are within 25 m of a mapped shoreline. Green markers identify 2,698 of
these at 0.5–5 m above nearby water and at least 0.5 m above terrain.
Yellow covers the other points. These include low wading sites. The
scenario identifies a bird activity and position. The supporting object
is unknown. The coordinates stay fixed even if the rendered mesh moves.

**Grand Bird Watch → Spawn Map** starts **Off** for all four birds. The
right-hand atlas draws every candidate for the selected species. Green marks
roosts or high kingfisher perches, yellow marks feeding, hunting or other
shoreline points. Small clusters can overlap at world scale. Set a waypoint
and switch **地图范围** to 2 km or 500 m to inspect that area. Clearing the
waypoint returns the focus to the player. The game’s native map gets the
nearest 24 exact pins per page. **下一批地图标记** advances the page. **地图标记**
shows its range, count and first distance. **只看高处栖枝** filters only
kingfishers. The map includes occupied and submerged points for inspection. Birds at different sites can rest concurrently.
One active controller handles watch, flight and fishing. It plays stock
sparrow clips at the indexed coordinates without reserving a live engine
scenario handle.

### Discovery

The model now has its own discovery label (`0x2EB683EA`). It is the 61st
entry in both the Birds collection and the corresponding story stat list.
Both sexes share the entry. No save edits or forced discoveries are made.
The optional Progress card uses its own title, photo and description.
The ASI registers the title (0x2EB683EA). KingfisherGrid.luau registers the
description (0x86452858) separately from the picture. Both read the stock
sparrow label to detect Simplified Chinese and fall back to English. No game
language archive is changed. The title and description share the same discovery
condition for both sexes. Their text keys must remain distinct.

After starting story mode, check vise.log for 'Kingfisher: discovery name',
'KingfisherGrid: description ready' and 'KingfisherGrid: picture ready'.
The description can load even if the picture is missing. To update an old
title-only card, leave Progress, rescan VISE VFS and reopen Animals → Birds.
If the game has cached the dataset, the new entry is read at the next launch.

## Fishing and flight

Open **Grand Bird Watch → Animation Preview** to inspect a single clip.
Select **选择动作** and a **动作编号** number, then press **播放所选动作一次**.
The first press creates a separate bird four metres ahead of the camera
(six at 10x). Standard flight clips start two metres above the ground.
The three new species' custom actions use their foot height at ground level.
A moving Walk & Pause in Natural mode carries its final position into the
next action. Changing the preview angle during the run takes effect when
the walk finishes. Hold Still keeps the original location throughout.
Aim at dry land where terrain collision has loaded. AI and collision are off.
Each playback clears the previous test birds and creates a new bird at the same anchor. **动作进度** shows the
requested clip and status. **清除所有测试鸟** cancels a pending spawn or
removes that bird. Turn the toggle off before reloading the plugin.

Preview uses the full clip at original speed and holds its last frame.
The 81 sparrow clips include four LOD clips and two carried poses for
the bird. **Death** 1 is the dying motion and 2 through 5 are static poses.
The separate kingfisher actions show the original dive, return and feeding clips.
Use **翠鸟俯冲捕鱼并返回** for the full route, live fish, impacts and swallow timing.

In normal fishing, a bird leaving a perch uses a level or rising takeoff.
The script switches between acceleration, fast wingbeats, short bounds on
longer routes, hovering, a downstroke during the plunge and braking before
landing. Wing cycles run at 4x. The flight path and prey follow their own
clock. Perched birds cycle through the base and three idles. Feeding keeps
the calibrated base pose. A dying bird can play the stock dying clip until
the engine takes over physics. Ctrl+Shift+J reports status. Ctrl+Shift+K
requests a test bird near water.

The physical bird follows the plunge to 15 cm below the sampled water
surface. The plugin supplies velocity through entry and exit, enables
collision for the dive and leaves water effects to the game. Look for
`water contact confirmed by engine` in vise.log. Contact alone does
not establish whether the water renderer produced a visible splash.

All scripted landings use the native shoreline index. A new perch search starts
within 11 m of the water exit or bird and expands to 25 m. It checks flight
and body clearance and tries curved routes around obstacles. The old
tree search, wood contact and moving branch probes are dormant. A bird
without a clear route to a native site continues in low flight.

The prey uses the stock `crf_shark_tiger_m_00_body_00+hi.zdd` geometry
at 1:55 scale (73.4 mm at 100%). Each spawn draws a uniform size from
50% to 110% in 1% increments, about 36.7 to 80.8 mm at normal bird size.
The Prey row shows the percentage. Smaller fish kick faster and take less
time to swallow. The strike angle follows the distance from the grip to
the nose while the feet and grip stay on the bird's original scale.
The build samples its albedo into five prop
shader swatches. The shark population and full-size models stay unchanged.
VISE VFS registers the scaled fish as an independent model using
`gbw_kingfisher_prey.zdr` and a one-entry `gbw_kingfisher_prey.ztyp`.
On first launch check `vise.log` for `registered_addon` and
`requested_map_types` on the two files. During Test Fishing look for
`fish reached measured bill` or `fish reached estimated grip`.
The latter uses a sampled grip when live head, jaw or nape data is unavailable.
Three `native flap sample` lines give head distance and wrist span in metres.
A negative reading indicates unavailable data.

The fish struggles in short bursts from capture through the return flight.
On the branch each blow weakens the kicks. A final twitch after the third
blow gives way to passive movement with the bill. The reference clip
shows four contacts near 2.70, 4.86, 7.32 and 10.84 s. Gaps vary around
2.16, 2.46 and 3.52 seconds by up to 100, 100 and 140 ms respectively.
The body turns before the bill rises. Each downswing accelerates for
76–96 ms, stops with the nose near foot height, then rebounds in two
stages. The tail swings past the bite while the bird is still low.
The fourth blow switches sides.

The plugin pins the fish to the head on landing and then pivots it at
the measured bill. A level reading before the strike sets the pitch
around the feet. The live grip and fish length determine the remaining
rotation for contact. Test Fishing logs the target nose height relative
to the native perch in millimeters at 1x. This is a pose target. Physics
contact with the supporting mesh is not measured.
After two changes of grip the nose faces inward. Three short lifts draw
the fish in. The controller holds the pose for 550 ms after the turn,
600 ms after the first gulp and 650 ms after the second. The bite sits
8 mm deeper in the bill, on the narrow section behind the dorsal fin. The rigid prop scales down as it
enters the throat, keeping the tail on its path until it disappears.
After the last gulp the bird lowers its bill smoothly to the resting pose.
The stock perch supplies the head and jaw pose throughout. The controller
holds the native anchor and corrects the standing offset from the foot
bones when available. Feeding resumes after a clip interruption. A
missed catch still permits landing. Test Fishing holds until Stop Test.

During free flight the plugin guides nearby kingfishers toward 2.4 m above
water or terrain when they climb too high. It allows extra clearance over
rising ground and leaves the dive and landing paths alone.
Nearby birds idling within 30 cm of terrain for 0.85 seconds can trigger
a search for a native perch. A free bird stuck in water for 300 ms gets
an upward takeoff impulse and a low flight target. The dive has its own
water physics. A stationary bird can resume watching when it is already
at a native perch.

The bird scans from its perch with small downward looks. The initial wait
is randomized between 7 and 15 seconds, or 30 and 50 seconds after a meal.
These intervals are gameplay tuning. Before departing it checks the water
surface and the round trip between the perch, hover and water exit.
Automatic fishing searches in rings out to 40 m around the perch.
The bird has more time for outbound and return flights on long routes.
It dives toward the perch, returns along the verified path, beats and
swallows its catch, then watches again. After 24 seconds of unsuccessful
water searches it leaves the perch to look elsewhere. A disturbance
or a manual test can interrupt the watch.
**翠鸟俯冲捕鱼并返回** keeps its original camera-facing perch and waits for
**停止捕鱼或落枝** after a single outing.

**Call** uses [Marie-Lan Taÿ Pamart's lake crossing recording, XC476785](https://xeno-canto.org/476785)
during free flight, takeoff and empty-bill flight. **Sing** uses the
five-note phrase from [Jairam Vijayan's recording of a bird in a teak tree,
XC758306](https://xeno-canto.org/758306), tagged “call, song”. A bird sings
only while resting on a confirmed perch with an empty bill. Ground idle,
hunting hover, plunge, carrying prey and feeding are silent.

Both edited excerpts use [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
The package includes credits and edit details in `XC476785.md` and `XC758306.md`.
One shared XAudio2 voice plays a rapid burst of 2–4 recorded whistles
at takeoff or on first hearing a flying bird. The burst lasts 535–1090 ms.
Landing or diving cuts it short. Perched phrases remain 14–26 seconds
apart. Playback uses the default output device.
Pan and gain follow camera yaw and distance, fading to silence
at 42 metres. The game effects volume slider does not control this voice.
Without an output device, hunting continues and audio retries on a later call.

## VISE Menu

Open VISE Menu with F4 or Insert and choose **Extensions & Custom Menus**
then **Grand Bird Watch**. The menu is optional. The plugin retries
registration if VISE Menu loads later. **更多翠鸟工具** expands the page
to show perching, size, audio previews, logging and detailed statistics.

| Control | Behavior |
| --- | --- |
| 野生翠鸟出现频率 | Change the wild kingfisher chance per eligible perch area from 0.5x to 7x. Default 3x. |
| 在水边栖枝生成翠鸟 | Spawn facing you at a free on-screen native perch within 120 m, elevated sites first. Stop Test releases it. |
| 刷新附近野生鸟 | Refill local ambient birds using the current population pools. See Bird Refill for results. |
| 查找翠鸟一次（120 米） | Mark the closest tracked wild kingfisher, falling back to a manual bird. |
| 地图显示全部生成点 | Show the selected bird's full atlas and native pins. Off by default. |
| Map View / Next Sites | Zoom around a waypoint or player, or page through 24 native pins. |
| 生成方式 | Natural follows the daily routine. Fixed previews preserve the position across new birds. |
| 在眼前生成 | Place the selected bird ahead of the camera. |
| 在附近栖息地生成 | Use a nearby suitable site for the selected bird and time of day. |
| 翠鸟飞上附近树枝 | Fly to an indexed point within 25 m and stay until Stop Test. |
| 翠鸟俯冲捕鱼并返回 | Look at a native perch. Test fishing there, then press again after the bird returns to repeat. Same as Ctrl+Shift+K. |
| 试听翠鸟飞行叫声 | Play a three-whistle flight burst at the center of the stereo field. |
| 试听翠鸟枝头鸣声 | Play the perched phrase once at the center of the stereo field. |
| 停止捕鱼或落枝 | Cancel a manual hunt. Existing birds and queued spawns are preserved. |
| 写入调试日志 | Log a status snapshot to vise.log. Same as Ctrl+Shift+J. |

Test Fishing starts at an on-screen native perch within 120 m. Objects
between the camera and the perch do not disqualify a site. The controller
checks body clearance, the approach and the water lane. Each request creates a fresh bird. For each perch the controller first rechecks
the last accepted dive if in range, then tries up to eight water targets
from the game's water and terrain maps. A world-aligned spiral samples
the remaining area within 50 m of the perch. Test Fishing measures live
water height at the catch and checks for ground above it. The airborne
exit can cross the bank. Ambient hunts retain their own depth checks.
Banks up to 25 m above the water are supported. The search runs across
frames for up to six seconds. Last Action and vise.log distinguish missing
water readings, ground, height, player proximity, timeouts and blocked
flights. The log identifies body, approach and water lane obstructions.

Each click on **在眼前生成** queues a separate spawn, even during a hunt or while earlier
requests are loading. There is no manual spawn cooldown. The plugin uses
VISE Menu's async ped task helper to load the model, submit each request
and confirm the returned entity's model. Created / Pending / Failed counts
include birds requested by Test Fishing. A failed request is logged in vise.log.
Each new bird has visibility enabled and alpha set to 255, with checks at
200 ms and 1 s. Creation alone does not confirm rendering. The Locator row
shows the visibility and render readiness flags, direction and distance.
The HUD marks the most recent result for 60 seconds. A projected marker
can still be behind scenery. Use Write Debug Log to record locator status.
The plugin reads Vodka's TLS mapping at startup and logs the script slot
used by the bundled VISE task helper. The slot can differ between runs.
Find takes a single snapshot of known birds on demand. A reload clears the plugin's
record of manually spawned birds. The game population type alone cannot
prove origin.

The panel shows activity, prey, strikes, counters and discovery name
registration. The latter only indicates whether VISE accepted the label.
