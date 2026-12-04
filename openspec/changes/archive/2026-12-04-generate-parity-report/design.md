## Decisions

- Keep the existing Markdown capability rows and IDs in place. Remove the rolling paragraph, headline, category totals, and current assessment metadata from the tracked file.
- Reuse the checker’s existing counting rules for deterministic Markdown. Publish it from the parity gate in the shared manifest. On pull requests and master pushes, the guards job summary includes the checked SHA and report.
- Validate each snapshot against its own counts. Keep all existing snapshots in the tracker and provide a command that prints a row from an assessed checkout. A feature edit affects the live report immediately.
