# Design

## Which limit binds

`room_of` is the smaller of two figures:

- the room under the ceiling: the ceiling less the used memory and the
  reservations;
- the room under the host's available memory, less headroom.

The ceiling itself is the smallest of three limits: Memory Usage % of total
memory, `memory.max` and `memory.high`. The new pure function
`limit_of(reading, percent, reserved)` returns, for reporting in
`status.memory.limit`, the `Limit` behind the room
that `room_of` would use:

- `Host` when the available figure is the smaller;
- otherwise the ceiling's source. `Cgroup` wins a tie with Memory Usage,
  since raising the setting cannot lift a cgroup limit equal to it;
- `None` when the host reports nothing.

## Whether raising the setting would help

The binding limit alone is not enough. A request larger than the room at
any setting would be told to raise Memory Usage and still be refused. So
`Governor::reserve` decides at refusal time, with
`setting_refuses(reading, percent, reserved, bytes)`: the bytes exceed the
room at the current percent but fit the room at 100 %. It stores the answer
in a thread-local next to the refusal. `refuse()` resets the flag for every
other refusal path, so these never name the setting:

- an allocation that fails after the gate admitted it (`try_plane`);
- a scratch-full refusal (`record_refusal`).

`clear_refusal` forgets the flag. The bridge exposes it as
`memory_refused_by_setting()`.

`memoryLimitRefusal()` returns the percent and ceiling only when
`last_refusal()` is `Refusal::Memory` and that flag is set. So a scratch-full
refusal is never reported as the Memory Usage limit.

An open is refused by its decode budget on a worker, which records no
governor refusal. Crash recovery and the control server's open replies
therefore keep their wording.

## Wording

Each presenter has one whole translatable sentence for the limit case, which
keeps the command's remedy, for example:

> Could not fill: Kooka Pictura's Memory Usage limit (5 % of memory,
> 1.2 GB) is reached. Make a smaller selection, or raise Memory Usage in
> Edit > Preferences > Performance, then try again.

The shared `memoryRefusalMessage(action)`, Move, fill, Free Transform,
Image Size and Define Pattern each have one. The control server's `refused`
message for a gated edit becomes "not enough memory: the Memory Usage limit
(5 %) is reached; raise it in Edit > Preferences > Performance".

## Test pin

`set_memory_host_for_test(total, rss, available)` pins this thread's host to
those three figures. With 10 GiB total at 5 %, the ceiling is 256 MiB. An RSS
of 256 MiB then leaves no room under the ceiling, while 8 GiB available
leaves plenty under the host.
