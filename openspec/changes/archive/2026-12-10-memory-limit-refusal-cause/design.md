# Design

## Which limit binds

`room_of` is the smaller of two figures:

- the room under the ceiling: the ceiling less the used memory and the
  reservations;
- the room under the host's available memory, less headroom.

The ceiling itself is the smallest of three limits: Memory Usage % of total
memory, `memory.max` and `memory.high`. The new pure function
`limit_of(reading, percent, reserved)` returns the `Limit` behind the room
that `room_of` would use:

- `Host` when the available figure is the smaller;
- otherwise the ceiling's source. `Cgroup` wins a tie with Memory Usage,
  since raising the setting cannot lift a cgroup limit equal to it;
- `None` when the host reports nothing.

## Reading it at presentation

The refusal is typed (`Refusal::Memory`) but does not carry the limit. The
presenter reads `status.memory.limit` from `memory_status_json()` when it
builds the message. That is the same GUI-thread event as the refusal, so the
reading is current. The presenters need no new bridge function. A refusal
that comes back from a worker (Open, Save) reads the GUI thread's host,
which is the real host outside tests.

## Wording

`memoryLimitNote()` returns one whole, translatable sentence pair when the
Memory Usage limit binds, and an empty string otherwise:

> Kooka Pictura's Memory Usage limit (5 % of memory, 1.2 GB) is reached.
> Raise Memory Usage in Edit > Preferences > Performance, or close other
> documents, then try again.

`memoryRefusalMessage(action)` and the Move, fill, Free Transform and Image
Size presenters use "Could not %1: not enough memory." followed by the note,
instead of their host-memory advice. Crash recovery appends the note to its
own sentence. The control server's `refused` message becomes "not enough
memory: the Memory Usage limit is reached" in that case.

## Test pin

`set_memory_host_for_test(total, rss, available)` pins this thread's host to
those three figures. With 10 GiB total at 5 %, the ceiling is 256 MiB. An RSS
of 256 MiB then leaves no room under the ceiling, while 8 GiB available
leaves plenty under the host.
