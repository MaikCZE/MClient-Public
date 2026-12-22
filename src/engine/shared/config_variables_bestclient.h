// MClient: ported from https://github.com/BestProjectTeam/BestClient (zlib-licensed, same as
// DDNet) - "Finish Prediction": a HUD readout showing race progress % and predicted time
// remaining, based on a real pathfinding distance-to-finish computed once per map. Position and
// size are adjustable (see the X/Y/Scale cvars below) rather than BestClient's own draggable HUD
// layout system, which this fork doesn't have.

MACRO_CONFIG_INT(BcFinishPrediction, bc_finish_prediction, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Enable finish prediction (map progress % and time remaining)")
MACRO_CONFIG_INT(BcFinishPredictionShowAlways, bc_finish_prediction_show_always, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show finish prediction even before race start")
MACRO_CONFIG_INT(BcFinishPredictionTimeMode, bc_finish_prediction_time_mode, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Finish prediction time mode (0=remaining, 1=predicted finish time)")
MACRO_CONFIG_INT(BcFinishPredictionShowTime, bc_finish_prediction_show_time, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show finish prediction time")
MACRO_CONFIG_INT(BcFinishPredictionShowPercentage, bc_finish_prediction_show_percentage, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show finish prediction progress percentage")
MACRO_CONFIG_INT(BcFinishPredictionShowMillis, bc_finish_prediction_show_millis, 1, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Show finish prediction milliseconds")
MACRO_CONFIG_INT(BcFinishPredictionAnalyseTeleFreeze, bc_finish_prediction_analyse_tele_freeze, 0, 0, 1, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Analyse teleports and pass-through freeze walls for finish prediction")
MACRO_CONFIG_INT(BcFinishPredictionX, bc_finish_prediction_x, 2, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Horizontal position of finish prediction as percentage of screen width")
MACRO_CONFIG_INT(BcFinishPredictionY, bc_finish_prediction_y, 50, 0, 100, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Vertical position of finish prediction as percentage of screen height")
MACRO_CONFIG_INT(BcFinishPredictionScale, bc_finish_prediction_scale, 100, 50, 200, CFGFLAG_CLIENT | CFGFLAG_SAVE, "Size of finish prediction as percentage")
