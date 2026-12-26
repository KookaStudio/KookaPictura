## Context

The architecture index already assigns performance targets to ARCH-013 and
packaging to ARCH-014. Some dependent drafts still use earlier numbers.

## Goals / Non-Goals

Restore navigation and document the Linux build boundary. Leave desktop
features, installer changes and unrelated architecture numbering out of scope.

## Decisions

Keep the published IDs and identify ARCH-012 as unassigned. Cite in-tree build
and packaging inputs for current behavior and upstream standards for deployment
constraints. Separate storage expectations from claims of runtime coverage.

## Risks / Trade-offs

Release details can drift. Link the manifests and keep operational instructions
in DEVELOPING.md so maintainers can review build changes against the contract.
