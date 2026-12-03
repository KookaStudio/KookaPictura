## Process and authority

Start one helper per invocation using the packaged executable's private helper mode before Qt setup, with an explicit argument, sanitized environment and standard pipes only. Before evaluating input the Linux helper closes inherited descriptors above stderr and applies a syscall allowlist with a checked native architecture and no-new-privileges. Deny file opens, sockets, process creation and execution. If isolation is unavailable, fail closed. The engine is embedded without the QuickJS command-line std/os libraries or a module loader. The parent owns the wall deadline and kills and reaps a wedged helper. QuickJS also enforces a 64 MiB heap, 256 KiB stack and interrupt deadline. Use the fixed limits initially. The transport caps input, output and operation count independently of the VM's heap. The protocol is a bounded, versioned request and single response, and never carries file paths as instructions.

Qt owns source selection and optionally reads the installed script directory. A notifier added through the manager captures the user's selected source bytes or the canonical snapshot of a stored action and requires confirmation. Loading a PSD, action, or workspace cannot register a binding. Changed script files require approval before newly read bytes can execute. A notifier action is eligible only when all steps translate to the same allowlisted operation used for a script. Invalidate approval on observed action-content or identity change, including deletion followed by identical recreation. Across launches, approval compares the available action recipe and its library position because action files carry no persistent object identity. Native plugin capabilities, terminal control and arbitrary app command dispatch are outside this authority boundary.

## Document transaction

Give the helper one immutable snapshot of the active document and supported layer properties. Helper-side DOM writes update the local view and produce a typed edit journal. The editor treats the journal as input from an untrusted process: check schema, values, active document identity, revision and target identities again, stage all edits against a cloned document using existing operations, and commit a single history edit once every operation succeeds. Outputs, crashes, cancellation and staleness cannot partially publish edits. Queue notifier work only from completed editor operations, and skip events originating from scripts or notifier actions. Each event carries its originating document instance and generation. Matching bindings run in registration order. A successful binding advances the expected state for the other bindings from that event. Bound the queue and discard entries on document switch, close, or intervening generation change. Store binding metadata in application preferences, outside document files.

## Staged compatibility

Start with installed/Browse scripts, UTF-8 JS, a leading Photoshop target directive, active document dimensions and layer name/opacity/visibility, history grouping, the three Action Manager descriptor container types, the existing ID model and a deliberately enumerated action allowlist. The initial Action Manager accepts `Hd  ` / `hide` with an empty descriptor and `DialogModes.NO`, hiding the single captured active layer by the existing document operation. Open and New are the initial notifier events. A first-stage named action must translate entirely to this same empty-descriptor hide command. Other named actions, including any file command, remain unsupported. Unsupported calls make the invocation ineligible for publication even if JavaScript catches the exception. Document the event table and parameter support. Further stages are tracked by #620: richer DOM collections, representative ScriptListener parameterized actions including Emboss, scoped File/Folder and include semantics, and migration corpus coverage. ScriptUI, E4X and persistent named engines are outside the first compatibility stage. File/Folder must stay unavailable until capabilities can be granted through #621.

## Verification and packaging

Run the binding spike on assigned Linux verification hardware. Measure cold and warm helper launch and a small DOM transaction, record the executable size increment, confirm the editor stays responsive through timeout, cancellation and close, and smoke the portable launcher. The draft contract specifies these measurements and a 30-second default timeout, with the interrupt expected within a second of that deadline. Record hardware, sample count and latency distribution. Review dependency provenance, prebuilt platform bindings and license allowlist before release.

## Supported script examples

Installed source is read from the application configuration directory's `scripts` folder at startup. Browse accepts individual files from other locations. Both routes run UTF-8 source up to 256 KiB. A selected script can inspect and edit only its captured active layer. A no-op creates no history entry. `suspendHistory` accepts a JavaScript callback and folds into the top-level script's edit.

```js
#target photoshop
app.activeDocument.activeLayer.opacity = 50;
app.executeAction(charIDToTypeID("Hd  "), new ActionDescriptor(), DialogModes.NO);
```

Open and New are the only initial notifier events. The manager approves specific source bytes or the current recorded hide recipe. The script's main request exposes no document paths or file handles. Startup autorun, broader Action Manager and DOM coverage, File/Folder grants, additional JSX directives, and ScriptListener Emboss remain open under #620. See #621 for user-facing limits, grants, cancellation controls, progress and console.
