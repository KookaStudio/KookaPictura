# Spec Delta

## MODIFIED Requirements

### Requirement: Artistic filter dialog defaults

Each Artistic dialog SHALL open on these defaults, and its kind with an empty slot list SHALL map to the same values: Colored Pencil 4 / 8 / 25; Cutout 4 / 4 / 2; Dry Brush and Fresco 2 / 8 / 1; Film Grain 4 / 0 / 10; Neon Glow 5 / 15 with a blue (0, 0, 255) glow; Paint Daubs 8 / 7 / Simple; Palette Knife 25 / 3 / 0; Plastic Wrap 15 / 9 / 7; Poster Edges 2 / 1 / 2; Rough Pastels 6 / 4 / Canvas / 100 % / Relief 20 / Light Bottom; Smudge Stick 2 / 0 / 10; Sponge 2 / 12 / 5; Underpainting 6 / 16 / Canvas / 100 % / Relief 4 / Light Top; Watercolor 9 / 1 / 1.

Colored Pencil, Rough Pastels and Watercolor SHALL show no foreground or background swatches. Rough Pastels and Watercolor SHALL retain their existing stand-ins for document colours. Rough Pastels and Palette Knife SHALL have no Seed control. Light Direction SHALL be a menu of the eight CS6 directions, placed below Relief with Invert below it, and a dialog of up to eight controls SHALL keep them in one column.

#### Scenario: Dialogs open on their defaults

- **WHEN** the Plastic Wrap, Palette Knife, Colored Pencil, Watercolor, Rough Pastels, and Underpainting dialogs open
- **THEN** their values are 15 / 9 / 7; 25 / 3 / 0; 4 / 8 / 25 / seed; 9 / 1 / 1 / seed; 6 / 4 / Canvas / 100 / 20 / Bottom / off; and 6 / 16 / Canvas / 100 / 4 / Top / off / seed

#### Scenario: Underpainting stays in one column

- **WHEN** the Underpainting dialog opens
- **THEN** every slider sits in the same column

## ADDED Requirements

### Requirement: Colored Pencil captures the background color

A new Colored Pencil application SHALL capture the current application background swatch (the background color in the shared foreground/background color state) when its filter session begins and use that RGB as paper color, independently of any document Background layer. The direct dialog and Filter Gallery SHALL use the same captured color for all previews and the committed result, including asynchronous work and Smart Filter application. A fresh gallery session SHALL apply its capture to restored and newly added Colored Pencil effects. The color SHALL be stored with the filter parameters so subsequent replay does not depend on the then-current swatch. Editing an existing Smart Filter SHALL retain its stored paper color when controls change; legacy entries without a stored color SHALL retain white. Legacy empty or four-slot Colored Pencil parameters lacking color SHALL retain white paper and their existing slider and seed defaults. Gallery stacks SHALL distinguish legacy and extended Colored Pencil entries unambiguously, including mixed stacks, and preserve each entry through preview, persistence, replay and editing.

#### Scenario: Direct preview and commit use the captured color

- **WHEN** Colored Pencil is opened with a nonwhite background, previewed asynchronously, and committed
- **THEN** preview and commit use that captured RGB and produce matching results for the same source and settings

#### Scenario: Gallery uses the captured color

- **WHEN** Colored Pencil is added in Filter Gallery with a nonwhite background and previewed and committed
- **THEN** both gallery preview and committed output use the captured RGB and match the equivalent direct application

#### Scenario: Saved Smart Filter retains its paper color

- **WHEN** a Colored Pencil Smart Filter is saved with a nonwhite background, the background changes, and the document is reopened or the filter re-rendered
- **THEN** the filter retains its captured color and reproduces the same result

#### Scenario: Repeat and action replay retain the paper color

- **WHEN** a Colored Pencil application is repeated or recorded and replayed after the background changes
- **THEN** replay uses the color captured in the original application

#### Scenario: Legacy parameters retain white paper

- **WHEN** empty or legacy four-slot Colored Pencil parameters are resolved or replayed under a nonwhite current background
- **THEN** they use white paper and preserve the original parameter defaults and values

#### Scenario: Background swatch is the color source

- **WHEN** the application background swatch differs from the document Background layer and Colored Pencil is applied
- **THEN** the paper color is captured from the application background swatch

#### Scenario: Fresh gallery session captures a new swatch

- **WHEN** a gallery session containing Colored Pencil is committed, the background swatch changes, and a fresh gallery session restores the previous stack
- **THEN** restored Colored Pencil effects and effects added in the new session use the new session's captured swatch for preview and commit

#### Scenario: Smart Filter editing retains paper color

- **WHEN** a direct or gallery Colored Pencil Smart Filter is edited after the background swatch changes, a visible setting is changed, and the edit is accepted
- **THEN** its stored paper color remains unchanged, including white for a legacy entry, and the resulting render uses that color

#### Scenario: Mixed gallery stacks preserve entry boundaries

- **WHEN** a gallery stack contains legacy and extended Colored Pencil entries before and after other effects and is previewed, saved, reopened, replayed, and edited
- **THEN** every effect retains its own settings and paper color, with legacy entries using white, including in scaled preview
