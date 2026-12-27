## ADDED Requirements

### Requirement: Paint Bucket default Tolerance

The Paint Bucket's Tolerance SHALL default to 16, so that with default options a
closed outline more than 16 levels from the clicked colour on any channel stops
the fill. Options a user already saved SHALL keep their Tolerance.

#### Scenario: The options bar shows the default [bucket_default_tolerance]

- **WHEN** the Paint Bucket options bar opens with default options
- **THEN** Tolerance shows 16

#### Scenario: An outline in a similar colour stops the fill [bucket_similar_outline]

- **WHEN** the user clicks inside a closed `(212, 56, 217)` outline on a `(218, 79, 223)` background with default options
- **THEN** the inside is filled, and the outline and the area outside keep their colours
