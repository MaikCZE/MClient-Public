# MClient Public Edition

Open-source **DDraceNetwork (DDNet)** client with modern UI themes, Now Playing HUD, Discord Rich Presence, custom input prediction modes, live stats, and player quality-of-life tools.

[![Total Downloads](https://img.shields.io/github/downloads/MaikCZE/MClient-Public/total?style=for-the-badge&color=8A2BE2&label=Total%20Downloads)](https://github.com/MaikCZE/MClient-Public/releases)
[![Latest Release](https://img.shields.io/github/v/release/MaikCZE/MClient-Public?style=for-the-badge&color=22C55E&label=Latest%20Version)](https://github.com/MaikCZE/MClient-Public/releases/latest)
[![Latest Downloads](https://img.shields.io/github/downloads/MaikCZE/MClient-Public/latest/total?style=for-the-badge&color=3B82F6&label=Latest%20Downloads)](https://github.com/MaikCZE/MClient-Public/releases/latest)

## Download

Grab the latest **`MClient-windows.zip`** from the [Releases page](https://github.com/MaikCZE/MClient-Public/releases/latest), extract the entire zip into a folder, and run `DDNet.exe`.

Website: [https://mclient.maikcze.workers.dev/](https://mclient.maikcze.workers.dev/)

## Included Features

- **Custom UI Themes & Wallpapers** — 6 theme presets, custom accent color, opacity, roundness, and `data/themes/` wallpaper loader
- **Now Playing HUD** — draggable overlay reading your currently playing track locally via Windows SMTC (Spotify, YouTube Music, browsers, VLC) with album art and media hotkeys
- **Discord Rich Presence** — displays `Playing MClient`, menu status, and current track
- **MClient Online Presence** *(toggleable)* — shows other active MClient players in the server browser and scoreboard
- **MClient Fast Inputs** — `MDrift` (ping-adaptive), `MFlow` (velocity-smart hybrid), and `MPulse` (combined `0.001`-tick + ping scaling) alongside `Fast`, `Best`, `Saiko`, `Delta`, `F`, and `Cloud`
- **Pro HUD & Extras** — Mini-Map Radar, Hook/Hammer Practice Rings, Live Ping Sparkline, Quick-Chat Radial Wheel (`+mc_quickchat`), Auto-Screenshot on Finish/PB, Finish Summary Card, Edge Map Progress Bar, Update Checker
- **Tile Outlines** (ported from TClient), **Team Stats HUD**, **Map Stats** (local only), **Live Keystrokes**, **Smooth Spec Camera**, **Cursor size** (`tc_cursor_scale`), **Chat Translation**, **Moving Tiles in Entities**, **DDNet 128-team scoreboard**, and **Aspect Ratio** settings

## Code Signing Policy

Free code signing provided by [SignPath.io](https://about.signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).

### Team Roles
- **Committers and Reviewers:** [MaikCZE](https://github.com/MaikCZE)
- **Approvers:** [MaikCZE](https://github.com/MaikCZE)

Only release builds produced from this public repository via automated CI (GitHub Actions) are submitted for signing, and every release is reviewed and approved before publication.

## Privacy Policy

MClient does **not** contain ads, analytics, telemetry trackers, or account logins, and it never sells or shares personal data.

- **MClient Online Presence** *(optional, toggleable via `mc_online_presence`)*: When enabled, the client sends a periodic anonymous heartbeat (`player name`, `server address`, `client version`, and optionally current song title if opted in) to `https://mclient-presence.maikcze.workers.dev/heartbeat` solely to display online MClient badges in the server browser and scoreboard. Disabling `mc_online_presence` stops all requests immediately.
- **Now Playing HUD**: Reads media metadata strictly locally via Windows SMTC. It is not uploaded unless you explicitly opt in to sharing it with MClient Online.
- **Map Stats & Settings**: Stored locally on your computer only.
- **Chat Translation** *(optional)*: Only sends chat text to the translation provider you select when enabled.
- **Discord Rich Presence**: Uses the official local Discord SDK when Discord is running.

---

*Built on [DDNet](https://github.com/ddnet/ddnet) (zlib-licensed) with select [TClient](https://github.com/TaterClient/TClient) features.*
