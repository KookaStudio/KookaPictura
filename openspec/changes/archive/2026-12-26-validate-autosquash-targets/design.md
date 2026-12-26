## Decisions

Extend the conventional header pattern with a noncapturing prefix so the
same type, scope and subject checks apply to ordinary and autosquash commits.
Ignoring those messages entirely would allow unnumbered commits through.
Keep the existing total header length limit.

Use the CI oracle version and NODE_PATH with a separate npm prefix. Root
npm ci then leaves the oracle installation intact.
