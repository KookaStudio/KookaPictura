## Decisions

- Keep the existing Markdown capability rows and IDs in place. Remove the rolling paragraph, headline, category totals, and current assessment metadata from the tracked file.
- Reuse the checker’s existing counting rules for deterministic Markdown. Write it to the guards job summary with the checked SHA on pull requests and master pushes.
- Validate each snapshot against its own counts. Keep all existing snapshots in the tracker and provide a command that prints a row from an assessed checkout. A feature edit affects the live report immediately.
