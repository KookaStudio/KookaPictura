# document/memory-limit-refusal Specification

## Purpose
A "not enough memory" refusal says when the Memory Usage preference, not the host, is what ran out, and points to the setting (#1820).

## Requirements

### Requirement: The governor reports which limit binds

The memory governor SHALL report the limit that leaves the least room:
`usage` when the Memory Usage ceiling does, `cgroup` when a cgroup limit at or
below the Memory Usage share does, `host` when the host's available memory
less headroom leaves less room than the ceiling, and `none` when the host
reports no figure. The control server's `status.memory` object SHALL carry it
as `limit`.

#### Scenario: Each limit is reported [mlr_limit_kind]

- **WHEN** the room is computed for a 10 GiB host at 5 % with 256 MiB in use and 8 GiB available, for the same host with 100 MiB available, for a host whose 200 MiB cgroup is below the Memory Usage share, and for a host that reports nothing
- **THEN** the limits are `usage`, `host`, `cgroup` and `none`

#### Scenario: Status carries the limit [mlr_status_limit]

- **WHEN** the memory status JSON is written for a status whose limit is the Memory Usage ceiling
- **THEN** it carries `"limit":"usage"`

### Requirement: A refusal names the Memory Usage limit when it binds

When an edit is refused for a memory shortfall and the Memory Usage ceiling
is the binding limit, the presented message SHALL name Memory Usage, its
percent and its ceiling, and SHALL point to Edit > Preferences > Performance.
The shared refusal message, the Move, fill, Free Transform, Image Size and
crash-recovery wording, and the control server's `refused` error SHALL all
do so. When another limit binds, the message SHALL keep its host-memory
wording.

#### Scenario: Refusals under a low setting name it [mlr_names_setting]

- **WHEN** Memory Usage is 5 %, the host is pinned to 10 GiB total, 256 MiB in use and 8 GiB available, and a fill, a Move, an Image Size and an Add Layer are refused
- **THEN** each message names Memory Usage, "5 %" and Edit > Preferences > Performance, and none tells the user to free memory

#### Scenario: A host shortfall keeps its wording [mlr_host_wording]

- **WHEN** the host is pinned to no available memory and a Move is refused
- **THEN** the message says not enough memory and does not mention Memory Usage

#### Scenario: The control server says the limit is reached [mlr_control]

- **WHEN** Memory Usage is 5 %, the host is pinned as above, and `layer_op add` is sent
- **THEN** the error is `refused` and its message names the Memory Usage limit
