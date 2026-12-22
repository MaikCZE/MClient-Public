// MClient: fast input prediction + custom aspect ratio

MACRO_CONFIG_INT(McInputs, mc_inputs, 0, 0, 9, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Input prediction mode (0 = off, 1 = fast, 2 = best, 3 = saiko, 4 = delta, 5 = f, 6 = cloud, 7 = drift, 8 = flow, 9 = pulse)")
MACRO_CONFIG_INT(McFastInputAmount, mc_fast_input_amount, 20, 1, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "How many milliseconds fast input will apply")
MACRO_CONFIG_INT(McFastInputOthers, mc_fast_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply fast input to other tees")
MACRO_CONFIG_INT(McBestInputAmount, mc_best_input_amount, 0, 0, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input prediction amount in 0.01 ticks")
MACRO_CONFIG_INT(McBestInputSmoothing, mc_best_input_smoothing, 0, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input smoothing amount (0-100%)")
MACRO_CONFIG_INT(McBestInputLatencyComp, mc_best_input_latency_comp, 0, 0, 50, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input latency compensation (0-50%)")
MACRO_CONFIG_INT(McBestInputInterpolation, mc_best_input_interpolation, 1, 1, 3, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Best input interpolation mode (1 = linear, 2 = cubic, 3 = smooth)")
MACRO_CONFIG_INT(McBestInputOthers, mc_best_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply best input to other tees")
MACRO_CONFIG_INT(McSaikoInputAmount, mc_saiko_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Saiko input amount in 0.01 ticks")
MACRO_CONFIG_INT(McSaikoInputOthers, mc_saiko_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Saiko input to other tees")
MACRO_CONFIG_INT(McDeltaInputAmount, mc_delta_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Delta input amount in 0.01 ticks")
MACRO_CONFIG_INT(McDeltaInputOthers, mc_delta_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply delta input to other tees")
MACRO_CONFIG_INT(McFInputAmount, mc_f_input_amount, 0, 0, 5000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "F input amount in 0.001-tick units (0=off, 1000=1.000 ticks, max 5000=5.000 ticks)")
MACRO_CONFIG_INT(McFInputOthers, mc_f_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply F input to other tees")
MACRO_CONFIG_INT(McCloudInputAmount, mc_cloud_input_amount, 0, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cloud input amount in 0.01 ticks")
MACRO_CONFIG_INT(McCloudInputOthers, mc_cloud_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply cloud input to other tees")
// MClient inputs: Drift (ping-adaptive), Flow (velocity-smart hybrid), Pulse (combined 0.001-tick + ping + smart)
MACRO_CONFIG_INT(McDriftInputBias, mc_drift_input_bias, 0, -100, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Drift input manual bias in 0.01 ticks added to auto ping offset")
MACRO_CONFIG_INT(McDriftInputCap, mc_drift_input_cap, 250, 50, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Drift input maximum auto offset cap in 0.01 ticks")
MACRO_CONFIG_INT(McDriftInputOthers, mc_drift_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Drift input to other tees")
MACRO_CONFIG_INT(McFlowInputAmount, mc_flow_input_amount, 120, 0, 500, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Flow input amount in 0.01 ticks")
MACRO_CONFIG_INT(McFlowInputSmooth, mc_flow_input_smooth, 60, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Flow input low-speed smoothing blend (0-100%)")
MACRO_CONFIG_INT(McFlowInputOthers, mc_flow_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Flow input to other tees")
MACRO_CONFIG_INT(McPulseInputAmount, mc_pulse_input_amount, 1000, 0, 5000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Pulse input base amount in 0.001 ticks")
MACRO_CONFIG_INT(McPulseInputPingScale, mc_pulse_input_ping_scale, 35, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Pulse input live ping scaling (0-100%)")
MACRO_CONFIG_INT(McPulseInputOthers, mc_pulse_input_others, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Apply Pulse input to other tees")

MACRO_CONFIG_INT(McCustomAspectRatioMode, mc_custom_aspect_ratio_mode, -1, -1, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Aspect ratio mode (-1=legacy auto, 0=off, 1=preset, 2=custom)")
MACRO_CONFIG_INT(McCustomAspectRatioApplyMode, mc_custom_aspect_ratio_apply_mode, 0, 0, 2, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Aspect ratio apply mode (0=game only, 1=full, 2=game no hud)")
MACRO_CONFIG_INT(McCustomAspectRatio, mc_custom_aspect_ratio, 0, 0, 1000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Aspect ratio value x100 (0=off, presets: 125=5:4, 133=4:3, 150=3:2, custom: 100-1000)")
MACRO_CONFIG_INT(McCustomAspectRatioNum, mc_custom_aspect_ratio_num, 0, 0, 100000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom aspect ratio numerator (width), 0=unset")
MACRO_CONFIG_INT(McCustomAspectRatioDen, mc_custom_aspect_ratio_den, 0, 0, 100000, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom aspect ratio denominator (height), 0=unset")

MACRO_CONFIG_STR(McTranslateBackend, mc_translate_backend, 32, "google", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Translate backend (google, ftapi, libretranslate)")
MACRO_CONFIG_STR(McTranslateEndpoint, mc_translate_endpoint, 256, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "For backends which need it, endpoint to use (must be https)")
MACRO_CONFIG_STR(McTranslateKey, mc_translate_key, 256, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "For backends which need it, api key to use")
MACRO_CONFIG_INT(McTranslateAutoIncoming, mc_translate_auto_incoming, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Automatically translate incoming chat messages")
MACRO_CONFIG_STR(McTranslateIncomingTarget, mc_translate_incoming_target, 16, "en", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Language to translate incoming chat messages into")
MACRO_CONFIG_STR(McTranslateIncomingSource, mc_translate_incoming_source, 16, "auto", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Source language for incoming chat translation (use auto to detect)")
MACRO_CONFIG_STR(McTranslateIncomingIgnoreLanguages, mc_translate_incoming_ignore_languages, 128, "", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Semicolon-separated source languages that should not be auto-translated, e.g. ru; en; zh")
MACRO_CONFIG_INT(McTranslateAutoOutgoing, mc_translate_auto_outgoing, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Automatically translate your outgoing chat messages before sending")
MACRO_CONFIG_STR(McTranslateOutgoingTarget, mc_translate_outgoing_target, 16, "en", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Language to translate your outgoing chat messages into")
MACRO_CONFIG_STR(McTranslateOutgoingSource, mc_translate_outgoing_source, 16, "auto", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Source language for your outgoing chat translation (use auto to detect)")
MACRO_CONFIG_INT(McTranslateOutgoingStripPunctuation, mc_translate_outgoing_strip_punctuation, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Remove commas and periods from translated outgoing chat messages")

MACRO_CONFIG_COL(McModerationColor, mc_moderation_color, 8454016, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Color for flagged chat messages")
MACRO_CONFIG_INT(McModerationRainbow, mc_moderation_rainbow, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Cycle flagged chat message color through the rainbow instead of a fixed color")

// MClient: semicolon-separated KogIDs (see the "status" command's kog_id= field) of known
// moderators, so the scoreboard's moderator badge also shows up on THEIR row from everyone
// else's client - not just their own - without needing the server to broadcast auth state.
MACRO_CONFIG_STR(McModKogIds, mc_mod_kogids, 1024, "221414648031739943;219246511630843943;215220814054686759;220448872340652071;215049842093719591", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Semicolon-separated KogIDs of known moderators - shows the moderator badge on their scoreboard row from any client")

// MClient: compact single-row alternative to the default vote HUD box (description + progress
// bar + timer only, no reason/keybind-hint rows) for anyone who wants less on screen during a
// vote.
MACRO_CONFIG_INT(McMiniVote, mc_mini_vote, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Use a compact single-row vote HUD instead of the default box")

// MClient: ported from TClient - in entities view (cl_overlay_entities 100) also draws the map's animated
// freeze/unfreeze/death/stopper/hookable/unhookable quad layers, which entities view normally hides.
MACRO_CONFIG_INT(McMovingTilesEntities, mc_moving_tiles_entities, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show moving tiles in entities")

// MClient: live team stats HUD card (shown only when in a DDRace team with 1+ teammates).
MACRO_CONFIG_INT(McTeamStats, mc_team_stats, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show live team stats HUD when in a team with other players")
MACRO_CONFIG_INT(McTeamStatsX, mc_team_stats_x, 1, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Horizontal position of team stats HUD as percentage of screen width")
MACRO_CONFIG_INT(McTeamStatsY, mc_team_stats_y, 26, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Vertical position of team stats HUD as percentage of screen height")
MACRO_CONFIG_INT(McTeamStatsScale, mc_team_stats_scale, 100, 60, 180, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Scale of the team stats HUD in percent")
MACRO_CONFIG_INT(McUiTheme, mc_ui_theme, 1, 0, 5, CFGFLAG_CLIENT | CFGFLAG_SAVE, "UI color theme (0=Midnight Blue, 1=Violet Pulse, 2=Emerald Night, 3=Crimson Dark, 4=Amber Carbon, 5=Pure OLED)")
MACRO_CONFIG_INT(McMenuWallpaper, mc_menu_wallpaper, 1, 0, 4, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu wallpaper (0=None, 1=Vice Sunset, 2=Neon City, 3=Deep Space, 4=Digital Rain)")
MACRO_CONFIG_INT(McMenuWallpaperDim, mc_menu_wallpaper_dim, 30, 0, 80, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Dark tint over menu wallpaper (0-80%)")
MACRO_CONFIG_INT(McFocusMode, mc_focus_mode, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Hide HUD, chat, votes, and overlays for distraction-free gameplay")

// MClient: unique QoL visuals (freeze markers, save/milestone toasts, off-screen frozen teammate arrow)
MACRO_CONFIG_INT(McFreezeMarkers, mc_freeze_markers, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show subtle world markers at your last 5 freeze spots on the current map")
MACRO_CONFIG_INT(McToastBanner, mc_toast_banner, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show sleek animated toast notifications for saves, streaks, and team progress milestones")
MACRO_CONFIG_INT(McRescueArrow, mc_rescue_arrow, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show a directional arrow toward off-screen frozen teammates in your team")

// MClient signature unique features (#1-#12)
MACRO_CONFIG_INT(McSplitDelta, mc_split_delta, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show split delta (+/-s) vs your personal best at 25/50/75/90% milestones")
MACRO_CONFIG_INT(McClutchMode, mc_clutch_mode, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Pulse screen edge and show CLUTCH badge when you are the last alive in your team")
MACRO_CONFIG_INT(McSavedByToast, mc_saved_by_toast, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show toast notification telling which teammate saved you from freeze")
MACRO_CONFIG_INT(McAutoTheme, mc_auto_theme, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto-switch UI theme and menu wallpaper based on local time of day")
MACRO_CONFIG_INT(McTeamCompass, mc_team_compass, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show a subtle directional dot ring around your tee for teammates")
MACRO_CONFIG_INT(McSessionCard, mc_session_card, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show live session stats card overlay")
MACRO_CONFIG_INT(McCleanAura, mc_clean_aura, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show subtle glowing ring around your tee after staying unfrozen 30s/60s/120s")
MACRO_CONFIG_INT(McDemoMarkers, mc_demo_markers, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Auto-add demo timeline markers on saves and progress milestones while recording")
MACRO_CONFIG_INT(McTeamMvp, mc_team_mvp, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show gold crown on the top saver in Team Stats HUD")
MACRO_CONFIG_INT(McAfkBadge, mc_afk_badge, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show subtle AFK timer tag above players idle for 30+ seconds")
MACRO_CONFIG_INT(McFinishBurst, mc_finish_burst, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show theme-colored celebration ring burst when finishing a map")
MACRO_CONFIG_INT(McMuteUnfocused, mc_mute_unfocused, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Automatically mute game sound while alt-tabbed out of the window")

// MClient: custom theme controls (#1), custom wallpaper auto-loader (#2), keystrokes (#4), smooth spec cam (#7)
MACRO_CONFIG_INT(McThemeCustomAccent, mc_theme_custom_accent, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Override the active UI theme accent color with a custom color")
MACRO_CONFIG_COL(McThemeAccentColor, mc_theme_accent_color, 10813439, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Custom UI theme accent color")
MACRO_CONFIG_INT(McThemePanelAlpha, mc_theme_panel_alpha, 78, 30, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Menu panel opacity over wallpapers (30-100%)")
MACRO_CONFIG_INT(McThemeRounding, mc_theme_rounding, 8, 0, 14, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Corner roundness for menu UI buttons and panels")
MACRO_CONFIG_STR(McMenuWallpaperFile, mc_menu_wallpaper_file, 128, "vice_sunset.png", CFGFLAG_CLIENT | CFGFLAG_SAVE, "Filename inside data/themes/ to use as menu wallpaper")

MACRO_CONFIG_INT(McKeystrokes, mc_keystrokes, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show live keystrokes overlay (A/D/Jump/Fire/Hook)")
MACRO_CONFIG_INT(McKeystrokesMouse, mc_keystrokes_mouse, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show Fire/Hook buttons in keystrokes overlay")
MACRO_CONFIG_INT(McKeystrokesSpec, mc_keystrokes_spec, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show spectated player's inputs in keystrokes overlay")
MACRO_CONFIG_INT(McKeystrokesX, mc_keystrokes_x, 1, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Keystrokes overlay X position (%)")
MACRO_CONFIG_INT(McKeystrokesY, mc_keystrokes_y, 72, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Keystrokes overlay Y position (%)")
MACRO_CONFIG_INT(McKeystrokesScale, mc_keystrokes_scale, 100, 60, 180, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Keystrokes overlay scale (%)")
MACRO_CONFIG_INT(McKeystrokesAlpha, mc_keystrokes_alpha, 82, 20, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Keystrokes overlay background opacity (%)")

MACRO_CONFIG_INT(McSmoothSpecCam, mc_smooth_spec_cam, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Smoothly glide the camera while spectating players")
MACRO_CONFIG_INT(McSmoothSpecCamSpeed, mc_smooth_spec_cam_speed, 10, 2, 30, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Speed/responsiveness of smooth spectate camera easing")

// MClient: Windows Now Playing HUD (Spotify / YouTube Music / YouTube / browsers via SMTC)
MACRO_CONFIG_INT(McNowPlaying, mc_now_playing, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show Now Playing song HUD from Spotify, YouTube Music, YouTube, etc.")
MACRO_CONFIG_INT(McNowPlayingShowPaused, mc_now_playing_show_paused, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Keep showing Now Playing HUD dimmed when paused")
MACRO_CONFIG_INT(McNowPlayingShowSource, mc_now_playing_show_source, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show app/browser name next to the artist")
MACRO_CONFIG_INT(McNowPlayingX, mc_now_playing_x, 1, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Now Playing HUD X position (%)")
MACRO_CONFIG_INT(McNowPlayingY, mc_now_playing_y, 94, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Now Playing HUD Y position (%)")
MACRO_CONFIG_INT(McNowPlayingScale, mc_now_playing_scale, 100, 60, 180, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Now Playing HUD scale (%)")
MACRO_CONFIG_INT(McNowPlayingAlpha, mc_now_playing_alpha, 86, 20, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Now Playing HUD opacity (%)")
MACRO_CONFIG_INT(McNowPlayingMaxWidth, mc_now_playing_max_width, 260, 120, 420, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Maximum text width of Now Playing HUD")

// MClient: anonymous online presence across all MClient versions (opt-out)
MACRO_CONFIG_INT(McOnlinePresence, mc_online_presence, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Share anonymous online status and show MClient badges & online count")
MACRO_CONFIG_INT(McPresenceShareSong, mc_presence_share_song, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Optionally share currently playing song with other MClient users")

// MClient: #1 Discord Rich Presence customization
MACRO_CONFIG_INT(McDiscordRpc, mc_discord_rpc, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show rich MClient status (map, team, optional song) on Discord")
MACRO_CONFIG_INT(McDiscordRpcSong, mc_discord_rpc_song, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Include Now Playing song in Discord Rich Presence")

// MClient: #2 Mini-Map Radar
MACRO_CONFIG_INT(McMinimap, mc_minimap, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show translucent in-game mini-map radar with teammates")
MACRO_CONFIG_INT(McMinimapX, mc_minimap_x, 98, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Mini-map radar X position (%)")
MACRO_CONFIG_INT(McMinimapY, mc_minimap_y, 30, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Mini-map radar Y position (%)")
MACRO_CONFIG_INT(McMinimapSize, mc_minimap_size, 100, 60, 180, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Mini-map radar size (%)")
MACRO_CONFIG_INT(McMinimapAlpha, mc_minimap_alpha, 78, 25, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Mini-map radar opacity (%)")

// MClient: #3 Hook/Hammer Practice Rings
MACRO_CONFIG_INT(McPracticeRings, mc_practice_rings, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Drop fading timing rings where you hammer or hook")

// MClient: #4 Live Ping & Packet-Loss Sparkline Graph
MACRO_CONFIG_INT(McPingGraph, mc_ping_graph, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show live ping sparkline graph overlay")
MACRO_CONFIG_INT(McPingGraphX, mc_ping_graph_x, 2, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ping graph X position (%)")
MACRO_CONFIG_INT(McPingGraphY, mc_ping_graph_y, 56, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ping graph Y position (%)")
MACRO_CONFIG_INT(McPingGraphScale, mc_ping_graph_scale, 100, 60, 180, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Ping graph scale (%)")

// MClient: #5 Now Playing album art toggle
MACRO_CONFIG_INT(McNowPlayingArt, mc_now_playing_art, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show album art thumbnail in Now Playing HUD when available")

// MClient: #6 Join-Friend / Join-MClient notification toast
MACRO_CONFIG_INT(McJoinToasts, mc_join_toasts, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show toast when a friend or MClient user comes online")

// MClient: #7 Quick-Chat Radial Wheel (bind <key> +mc_quickchat)
MACRO_CONFIG_INT(McQuickChatWheel, mc_quick_chat_wheel, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable Quick-Chat radial wheel (+mc_quickchat)")

// MClient: #8 Auto-Screenshot on map finish / PB
MACRO_CONFIG_INT(McAutoSsFinish, mc_auto_ss_finish, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Automatically take a screenshot when finishing a map")
MACRO_CONFIG_INT(McAutoSsPbOnly, mc_auto_ss_pb_only, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Only auto-screenshot when beating your personal best")

// MClient: Update checker (#8), Team Finish Summary card (#3), Edge Progress Bar (#7), Menu Intro Music
MACRO_CONFIG_INT(McUpdateCheck, mc_update_check, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Check GitHub for newer MClient releases on startup")
MACRO_CONFIG_INT(McFinishSummary, mc_finish_summary, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show summary card with MVP and freezes when finishing (ESC to close)")
MACRO_CONFIG_INT(McProgressBar, mc_progress_bar, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show thin glowing map progress bar along top/bottom edge")
MACRO_CONFIG_INT(McProgressBarPos, mc_progress_bar_pos, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Progress bar edge (0=Top, 1=Bottom)")
MACRO_CONFIG_INT(McProgressBarHeight, mc_progress_bar_height, 3, 2, 8, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Progress bar thickness")
