## ADDED Requirements

### Requirement: Wood Frame action parameter labels

The Actions tree SHALL render the compiled-in `Wood Frame - 50 pixel` action's
step names and recorded parameters in the Photoshop-style labels shown in the
action panel: the nested Play line `Play action “Frame Channel - 50 pixel” of
set “Default Actions”`, Make layer's `Using: layer` and `Name: “Frame”`,
Set Foreground Color's `To: CMYK color` and Cyan/Magenta/Yellow/Black fields,
Fill's `Using: foreground color` / `Using: gray`, `Opacity: …%`, and `Mode:
normal`, Add Noise's `Amount: 30`, `Distribution: gaussian`, and `With
Monochromatic`, Motion Blur's `Angle: 0` and `Distance: 10`, the layer-style
rows including `To: layer styles`, `Global Angle: -55°`, `Bevel & Emboss: bevel
& emboss`, `Highlight Opacity: 55%`, `Shadow Opacity: 40%`, `Style: inner
bevel`, `Depth: 15 pixels`, `Size: 8 pixels`, `Inner Shadow: inner shadow`,
`Distance: 10 pixels`, `Size: 40 pixels`, `To: channel “…”`, `To: Selection`,
`To: none`, and the `Delete channel “…”` step rows.

#### Scenario: Wood Frame tree labels render [ap_tree_wood_frame_params]

- **WHEN** the Wood Frame - 50 pixel action is expanded in the Actions tree
- **THEN** each step shows its documented name and parameter rows with the
  Photoshop-style labels, and Delete channel steps show only their step name
