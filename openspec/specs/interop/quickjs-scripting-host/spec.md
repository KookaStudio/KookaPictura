# interop/quickjs-scripting-host Specification

## Purpose
Run explicitly selected or approved JavaScript in a separate, bounded process and publish supported document edits as one undoable operation.

## Requirements

### Requirement: Bounded isolated execution

A script SHALL execute in a separate process with a heap, stack, wall-time and transport ceiling. The helper SHALL deny ambient filesystem and network access before evaluating user input. The parent SHALL reject malformed or oversized responses and safely reclaim the helper after cancellation or failure.

#### Scenario: Limits and unavailable capabilities [runtime-denial]

- **WHEN** a selected script loops, exceeds a resource limit or requests filesystem or network access
- **THEN** it fails without changing the document and the editor can accept a subsequent script

#### Scenario: Kernel rejects ambient I/O [kernel-isolation]

- **WHEN** a native probe attempts file and socket creation after worker setup
- **THEN** the kernel refuses both, and worker setup failure prevents evaluation

#### Scenario: Helper fails or exceeds protocol bounds [helper-failure]

- **WHEN** the helper crashes, stalls or sends an invalid or oversized response
- **THEN** the editor reports failure, reaps the helper and leaves the document and history unchanged

### Requirement: Stage document changes until successful completion

Supported DOM and Action Manager calls SHALL operate on a bounded snapshot and typed journal. On successful completion the editor SHALL validate the journal against the same document and publish all eligible edits together as one undoable history state.

#### Scenario: Successful document changes and undo [dom-undo]

- **WHEN** a script inspects document dimensions and changes the active layer's name, opacity or visibility
- **THEN** later reads in the script see the changes and one editor undo restores all previous values

#### Scenario: Script failure or changed target [transaction-discard]

- **WHEN** a script throws after staging an edit or the original target changes before publication
- **THEN** no script edit appears in the document or history

#### Scenario: Typed descriptor and supported action [action-manager]

- **WHEN** a script creates a typed descriptor and requests an allowlisted action using its supported ID
- **THEN** the shared action mapping resolves it and its edits use the same transaction as DOM edits

### Requirement: Explicit script selection and compatibility errors

File > Scripts SHALL run a user-selected UTF-8 JS/JSX source or an installed entry. The supported Photoshop target directive SHALL be accepted. An unsupported mechanism SHALL identify the unavailable API, directive or event.

#### Scenario: Browse and installed scripts [browse-and-discover]

- **WHEN** the user starts a supported script from Browse or from the installed list
- **THEN** the selected source runs and a leading Photoshop target directive is accepted

#### Scenario: Unsupported JSX and DOM calls [unsupported-jsx]

- **WHEN** a source requests an unsupported directive, E4X, DOM call or Action Manager event
- **THEN** the diagnostic identifies what is unsupported and the script journal is discarded even when JavaScript catches the exception

### Requirement: Run explicitly approved notifier bindings after commit

The Script Events Manager SHALL persist approved bindings. Enabled bindings SHALL run only after a supported event commits and SHALL exclude script- and notifier-originated events.

#### Scenario: Persist, fire and suppress recursion [notifier-lifecycle]

- **WHEN** the user adds a binding and restarts the editor
- **THEN** it runs once after a matching committed editor event and its own edits do not trigger it again

#### Scenario: Refuse revised or unapproved bindings [notifier-trust]

- **WHEN** a bound script or action changes, an action is removed or replaced, or a document attempts to introduce a binding
- **THEN** the new code does not execute

#### Scenario: Queued event retains its target [notifier-target]

- **WHEN** the triggering document changes, closes or loses focus before dispatch
- **THEN** the queued invocation is discarded without editing another document

### Requirement: Verify Linux binding and package behavior

The release verification SHALL record the QuickJS binding spike and a portable Linux launch and execution outcome.

#### Scenario: Packaged helper and editor lifecycle [package-spike]

- **WHEN** a reviewer exercises the supported script examples and cancellation from the portable Linux launcher
- **THEN** the helper starts, cancel and close leave the document intact, and timing and package size observations are recorded
