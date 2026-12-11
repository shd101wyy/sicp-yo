# spec/ — the claims wall

This directory holds the project's LAWS: claims about what the code must
do, stated outside the code they describe. Claims are written by humans —
a law is a promise, not a test — and each one is proved from the
contracts (`requires`/`ensures`) and invariants the code carries, never
from its implementation bodies. `yo verify ./spec --strict` is the gate:
it proves every law here and counts `assumed()`, `outside-subset` and
`unproven` as failures, so a green run means every claim is discharged.

Keep the wall in place: edit the claims here, and put the proofs — the
contracts, invariants and lemmas — next to the code they constrain.
`example.yo` is a seed law that already proves green; replace it with laws
about your own code. To keep every claim change under human review, add a
`/spec/ @<maintainer>` line to your CODEOWNERS file.
