# Comparing the C++ port with Rust iced-x86

The reference is [icedland/iced at fd8230c](https://github.com/icedland/iced/tree/fd8230c05488ea55e41a3432be0d40c1dc8b3353). The original C++ baseline is [binsnake/iced-cpp at 81c2830](https://github.com/binsnake/iced-cpp/tree/81c2830ae55cd9d49bd78a31e4660c9a201a93e7). The runs used Windows x64 Release builds.

## Changes from the original C++ port

| Difference from Rust | Original C++ | This port |
| --- | ---: | ---: |
| Different instruction code | 9,638 | 0 |
| Different instruction length | 8,616 | 0 |
| EVEX round trips that changed the memory displacement | 25,599 | 0 |
| Block relocation cases with any difference | 127 | 0 |

The first two rows use 101,398 upstream decoder, miscellaneous and memory fixtures across 16-, 32- and 64-bit modes. They include invalid data and optional extensions. Categories overlap. The counts describe these fixtures and cannot predict failure rates in another program.

### Why displacement scaling matters

For `62 F1 7C 48 10 50 01`, the last byte encodes a displacement scaled by 64. Rust decodes the load as `vmovups zmm2,[rax+40h]`. The original C++ round trip emitted a final byte of `06`, which changes the effective address to `[rax+180h]`. The updated decoder and encoder share the same scaling rules and preserve the address.

## Recorded comparisons

| Area | Cases | Differences |
| --- | ---: | ---: |
| Decoder fixtures | 101,398 | 0 |
| Encoder outcomes for valid decodes | 97,655 | 0 |
| Assembler selections and emitted bytes | 35,665 | 0 |
| Block encoding, relocations and offsets | 127 | 0 |
| Default formatting across five syntaxes and constant offsets | 116,587 | 0 |
| Formatter settings, symbols and numbers | 218,199 | 0 |
| Opcode metadata | 4,936 codes × 122 fields | 0 |
| Seeded byte sequences | 98,304 | 0 |

The encoders emitted identical bytes on 97,632 inputs and both rejected the same 23 inputs decoded with validation disabled. The assembler cases include 564 invalid inputs. Test sets overlap.

## Running native checks

Follow the [build instructions](../README.md#build-from-source) and run CTest. The Windows workflow builds both library types, runs the native tests and executes a decoder example. Each local build passed 359 native checks.

The comparison counts above come from separate development runs. The CI workflow runs the C++ regression suite only. The cross-language probes and raw data are outside this source distribution. The results leave other platforms, performance, callback sequences and untested instruction and option combinations open.
