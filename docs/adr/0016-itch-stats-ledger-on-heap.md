# ADR 0016: `itch_stats` allocates its ledger using calloc.
- **Status:** Accepted.
- **Date:** 26-12-2026.
- **Scope:** `apps/itch_stats.c`

## CONTEXT
`itch_stats` reports every statistic collected in one place: `struct stats`, its ledger. Every handler receives the ledger via the pointer `ctx` and updates it. The report is created using the ledger.

The ledger is large because it contains six arrays which are indexed directly by the field of the message it records. The size of those tables are therefore defined as the number of values the field can hold.

|   Table         |      Field & Index     |       Entries       |      Bytes           |
|-----------------|------------------------|---------------------|----------------------|
| `by_locate`     | stock locate(2 bytes)  |        65536        | 65536 x 8 = 524,288  |
| `name`          | stock locate (2 bytes) |        65536        | 65536 x 8 = 524,288  |
| `by_second`     | seconds since midnight |        86400        | 86400 x 8 = 691,200  |
| `stage_ts`      | `S` event code         |        256          | 256 x 8 = 2048       |
| `stage_count`   | `S` event code         |        256          | 256 x 8 = 2048       |
| `by_type`       | type byte              |        256          | 256 x 8 = 2048       |
| everything else |         -              |         -           | 8 + 8 + 8 = 24       |
| **Total**       |                        |                     | 1745944 (1.67MiB)    |

To guarantee correctness, every field (including elements in the arrays in the ledger) in the ledger must be initialised to zero. The handlers only ever increment, and the function `note_stage` treats (stage_count[code] == 0) as "this system event has not happened yet", so a non-zero starting value would corrupt every number in the report without any loud error.

**The decision is where should this object (the ledger) live, which specifies its lifetime, how many of it can exist, and can guarantee a starting value of zero.**

## OPTIONS CONSIDERED
1. **Automatic storage (a local variable in `main`, on the stack)**:
- The ledger fits under the Linux's 8MiB stack limit but only because of a limit the program did not set. `ulimit -s` can be lower and ASan can enlarge stack frames.
- Variables start indeterminate (C17 6.2.4). It will need to be initialised using "= {0}" which costs a 1.67MiB write at startup.
- **Verdict:** Rejected as correctness depends on the environment's stack limit.

2. **Static storage (static struct stats ledger inside `main` or at file scope)**:
- This is zero-initialised as specified by the language, in practice, would be placed in `.bss` and mapped as zero pages by the loader.
- There is zero allocation, nothing to free and cannot fail at run time.
- The number of ledgers would have to be specified when the code is written. Each ledger needing individual variables and they are alive for the whole run.
- A second use of the same ledger would require `memset`, as forgetting it would make the second run's counts include the first's silently.
- **Verdict:** Rejected, though it would work for `itch_stats` specifically as it stands but its pattern does not carry forward.

3. **Allocated storage using `malloc`**:
- The number of ledgers can be determined at run time
- Contents in the block are unspecified although at this size, glibc would most likely serve the request with fresh kernel pages which are zeroed out, so the program would probably produce correct results accidentally and would fail later when the size or allocation pattern changes. ASan does not detect reads of unitialised memory.
- **Verdicct:** Rejected as it requires two calls: `malloc` and `memset`.

4. **Allocated storage using `calloc`**:
- Zeroed by definition (C17 7.22.3.2) and all-bits-zero is the value 0 for every integer type (C17 6.2.6.2). Every field in the `struct stats` is an integer.
- Each call creates a new, independent object , created when needed and released by `free`.

## DECISION
`main` creates the ledger with `calloc(1, sizeof(*st))` after opening the source, and releases it with `free(st)` before closing the source.

The reasons for this decision:
1. **Every ledger is zeroed out by a named rule, with no reset step to worry about.** A new run gets a new object, never having to reuse one.
2. **The number of ledgers is decided at run time.** We check that the mmap and read source() produces the same reports. The cleanest form of this check is by running both in one process, each into its own ledger and comparing field by field. This means more input files or more sources need no code change.

## CONSEQUENCES
**Costs**
- **The failure path must be correct.** If `calloc` returns `NULL`, `main` must print `perror("calloc")` (with `errno`), close the already-open source and exit with non-zero. Resources are released in reverse order of acquisition.
- Freeing the allcoated memory must not be forgotten. LeakSanitizer catches this.

**Non-costs**
- **Untouched memory are not paid for.** glibc serves an allocation this large from fresh kernel pages and pages that are not touched are never physically allocated. On a normal day, most `by_locate` and `name` entries are never used, so resident memory is well below 1.67MiB
- No runtime overhead worth measuring as there is about one allocation per run.

## RULES THAT FOLLOW
- We use sizeof (*st), not sizeof(struct stats), so that the size follows the variable if its type changes.
- Separate ledgers stay independent only while each pointer stays with one user. When threads arrive in a later phase, a ledger must not be shared between them without synchronisation.


