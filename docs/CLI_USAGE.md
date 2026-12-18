# Command Line Interface (CLI) Usage

All functionalities are invoked through the single executable `bin/dnb_hla` compiled from the root directory.

## Dual-Blind Validation Command (validate)
Randomly samples board states and validates the computation results of two AI engines against each other.

**Basic Syntax:**
`./bin/dnb_hla validate -H <height> -W <width> -E <max_empty_edges> --ai1 <AI_1_class> --ai2 <AI_2_class> [options]`

**Required Parameters:**
* `-H, --height` : Board height
* `-W, --width` : Board width
* `-E, --num_max_empty_edge` : Maximum number of empty edges to sample from (Target E)
* `--ai1` : Baseline AI class name (e.g., `Negamax_tt`)
* `--ai2` : Test AI class name (e.g., `Negamax_tt_sd2` or `Random`)

**Optional Parameters:**
* `--ai1_tt_size` : TT capacity for AI_1 (default $2^{24}$)
* `--ai2_tt_size` : TT capacity for AI_2 (default $2^{24}$)
* `-n, --num_run` : Number of random games to simulate (default 100)
* `--seed` : Base random seed
* `--log` : Path to output error logs
* `--tag` : Version tag to identify this execution (used to prevent log pollution)
