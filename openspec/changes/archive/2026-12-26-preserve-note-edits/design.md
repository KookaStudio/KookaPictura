## Decisions

Commit pending author input before navigation. Keep creation options on the tool controller and persist them through tool options JSON. Share the page transform with crop handling. Carry the original PSD record with each marker so deletion and history retain the correct identity.

## Risks

Without a CS6 fixture the Pascal encoding is ambiguous. Prefer valid UTF-8 on input and otherwise use MacRoman. Preserve raw bytes when the author is unchanged.
