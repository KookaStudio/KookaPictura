# Design

`plan` computes the resulting source and target layers on clones.
`can_move_layer_effects` asks whether a plan exists and `move_layer_effects`
applies it, so the two cannot disagree. Cloning per hover is cheap because
pixel planes are shared. `styleable` alone excludes the Background.
