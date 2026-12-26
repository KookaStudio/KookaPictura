## Decisions

Follow the self-test budget convention and count literal matches, including
multiple occurrences on one line and comments. A text count avoids a C++
parser and includes inline methods. The number can fall below the ceiling.
Reject ceiling increases when a previous budget is available from the Git
base. The initial change installs the first ceiling.

Use the existing shared gate manifest for verify-fast, verify-full and
guards.yml, alongside the self-test budget. A temporary tree exercises the
real guard without touching any app files.

## References

The [GNU grep manual](https://www.gnu.org/s/grep/manual/grep.pdf) describes
matching output and directory exclusion in section 2.1 and distinguishes
no matches from read errors in section 2.3.
