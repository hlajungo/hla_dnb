# Algorithm & Validation Mechanism

## Core AI Engine
All AI engines (e.g., `Negamax_tt`) are implemented as Header-only classes with Templates to accommodate JIT dynamic injection of capacity sizes. They must implement the `get_search_result` interface.

## Combinatorial Weighted Sampling
To solve the issue of extremely uneven state space distribution in endgames, the validator forbids uniform distribution for sampling empty edge counts.
* **Probability Calculation:** Calculates the true state quantity of each layer $E$ (empty edge count) based on the binomial coefficient $\binom{N}{E}$.
* **Discrete Sampling:** Uses `std::discrete_distribution` with the binomial results as weights, ensuring the sampling density strictly matches the true game tree width.

## Minimal Mismatch Trace
When the validator detects a score discrepancy between two AIs, it triggers the `find_minimal_mismatch` routine.
This mechanism forces the execution of the disputed move and dives deep into the bottom of the tree until it finds the absolute error node where "all child nodes have identical scores, but the parent node's score differs."
