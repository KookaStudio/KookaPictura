# Design

## Context

The logging and telemetry contract documents privacy safeguards and leaves service ownership and consent UX open. Crash records, application logs, and document history follow separate paths and have different consent requirements. Pictura currently ships no telemetry endpoint.

## Goals / Non-Goals

- Define common safeguards for any approved collection path.
- Keep this draft at the planning stage. Add no code, dependencies, background jobs, or endpoint.

## Decisions

- **Pending release scope.** Local-only diagnostics would keep a bounded, inspectable queue on the device. Remote submission additionally requires an approved operator, HTTPS destination, disclosed schema and retention, and an approved consent flow. Deferral leaves telemetry inactive.
- **Pending consent.** Agree on where users opt in, what they see before they do, and how they inspect, clear, and withdraw consent. Any install identifier must be random and resettable if used.
- **Remote consent.** Keep local collection and remote transmission as separate consent scopes. Check the disclosed purpose and approved destination at collection and at upload. When either changes, require fresh remote opt-in and keep events collected locally or under the previous scope ineligible for upload under the new scope.
- **Proposed shared controls.** Use a fixed event schema with no free-form user data. Check consent and the process override before collection or transmission. Withdrawal purges pending events. Keep crash-report uploads separate and explicitly initiated.

## Risks / Trade-offs

Accepting arbitrary event fields could leak private document data. Queue limits and expiry need explicit values before implementation. Remote collection also depends on operator approval, network permission, and retention. Keep the approved baseline inactive while these choices remain open.
