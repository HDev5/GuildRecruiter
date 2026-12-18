# Guild Recruiter

A small [Nexus](https://raidcore.gg/Nexus) addon for Guild Wars 2. When you zone into a new map,
it copies your guild recruitment message to the clipboard and pops up a reminder.
**You post it yourself:** press **Enter**, **Ctrl+V**, **Enter**.

It never types or sends chat for you. That would break ArenaNet's macro rules
(one keypress = one action), so it's built to stay well within them.

## Install (2 minutes)
1. **Install Nexus** if you don't have it: [raidcore.gg/Nexus](https://raidcore.gg/Nexus).
2. Download **`GuildRecruiter.dll`** from the [latest release](../../releases/latest).
3. Put it in your Guild Wars 2 folder under `addons`, for example
   `C:\Program Files\Guild Wars 2\addons\GuildRecruiter.dll`.
4. In game, click the Nexus icon (top-left) → **Addons** → find **Guild Recruiter** → **Load**.

Nexus checks this page for updates, so you'll be told when a new version is out.

## Set it up
Open Nexus → **Options** → **Guild Recruiter**:
1. Type your recruitment message. The counter shows GW2's 199-character chat limit.
2. Pick which maps trigger it: **Open world** is on by default; WvW and instances/PvP are optional.
3. Adjust the **cooldown per map** (default 30 minutes) so you don't spam the same zone.

Optional: set a **"copy message" keybind** in Nexus → Keybinds (look for `KB_GUILDRECRUITER_COPY`).

## Using it
- Zone into a map. You'll see an alert and a small reminder window.
- Press **Enter**, **Ctrl+V**, **Enter** to post. Click **Dismiss**, or just ignore it, to skip.
- The map you're on when you log in doesn't trigger it, only zoning into a new one.

**Heads up:** it replaces whatever is on your clipboard when you zone. If that bothers you, untick
"Copy to clipboard automatically" and use the **Copy** button on the reminder instead.

## Troubleshooting
- **Not in the Addons list:** make sure the file is directly in `addons\`, not in a subfolder,
  and that Windows didn't block it (right-click the file → Properties → Unblock).
- **Nothing happens when zoning:** check the bottom of the options page. It shows the current
  map ID, and the map type must be ticked under "Trigger on these maps".

---

## For developers
Needs Visual Studio (C++ workload) and CMake 3.20+.
```
cmake -B build -A x64
cmake --build build --config Release
```
Produces `build\Release\GuildRecruiter.dll` (Nexus, ImGui 1.80) and an experimental arcdps build,
`arcdps_guildrecruiter.dll` (set `-DARCDPS_IMGUI_TAG=` to match your arcdps ImGui version).

`include/Nexus.h` is the official header from
[RaidcoreGG/RCGG-lib-nexus-api](https://github.com/RaidcoreGG/RCGG-lib-nexus-api) (MIT).
