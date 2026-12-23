extends Node
## What happens in this model's clips, as they play: a foot that lands, a blow that hits, a cue. Connect to it:
##     $SK_Guard/Events.happened.connect(func(event, bone, seconds): ...)
## Written by relay-art beside the models it exports. Once you have changed it, it is left as it is.

## `event`: footstep, hit, or the recipe's own word. `bone`: which foot or hand, or "". `seconds`: how long it goes
## on, or 0 for a moment.
signal happened(event: StringName, bone: StringName, seconds: float)

var _now := 0.0
var _last := {}


func _process(delta: float) -> void:
	_now += delta


## Called by the clips. Two that are blended each have the same foot land, and that is one step.
func tell(event: StringName, bone: StringName, seconds: float) -> void:
	var key := [event, bone]
	if _now - _last.get(key, -1.0) < 0.1:
		return
	_last[key] = _now
	happened.emit(event, bone, seconds)
