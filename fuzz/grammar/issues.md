# Grammar fuzz root-cause groups

One row is one root-cause group, not one minimized program.
The group key is the configs that differ from the host, the symptom, and the primary feature.

Minimized cases: 6
Root-cause groups: 4

| group | key | cases | representative seed | host |
| --- | --- | --- | --- | --- |
| R01 | sccz80-8080,sccz80-8085/value/rel | 2 | 8 | 01483cf9 |
| R02 | sccz80-8080,sccz80-8085/value/shift | 2 | 480 | 461f9a91 |
| R03 | 80cc-z80,80cc-8080,80cc-8085/crash/wide | 1 | 1010 | 000003f2 |
| R04 | sccz80-z80:split,sccz80-8080,sccz80-8085/value/shift | 1 | 1180 | 886c54bd |
