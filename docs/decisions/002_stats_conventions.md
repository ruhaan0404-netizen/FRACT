# Decision 002: Statistical Conventions (`fract_stats`)

- **Location & spread:** Report **median** and **IQR** ($Q_3 - Q_1$) rather than mean/std-dev because fuzzing time-to-crash distributions are heavily right-skewed and subject to right-censoring at the timeout.
- **Quartile convention:** R/NumPy Type 7 linear interpolation over sorted values ($i = p (n - 1)$, interpolating between $\lfloor i \rfloor$ and $\lceil i \rceil$). For $n = 1$, $\text{IQR} = 0$.
- **Significance test:** Two-sided **Mann-Whitney U** with average-rank tie handling, exact tie-correction term $\sum (t_k^3 - t_k) / (n(n-1))$, and normal approximation $p = \operatorname{erfc}(|z| / \sqrt{2})$. If $\sigma = 0$ (all values identical), return $z = 0, p = 1.0$ instead of `NaN`.
- **Effect size:** **Vargha-Delaney $A_{12}$** $= (R_1 / n_1 - (n_1 + 1)/2) / n_2$, representing $P(A > B) + 0.5\,P(A = B)$ ($0.5$ = no difference; $0.56/0.64/0.71$ = small/medium/large).
- **Censored trials:** Trials that hit `timeout_seconds` without a crash are recorded as `status=timeout, time_to_first_crash_s=-1` in `summary.csv` and mapped to `timeout_seconds` in statistical comparisons (never dropped).
- **Bootstrap CI:** Deterministic percentile bootstrap (`std::mt19937_64`, default `10000` iterations, `alpha = 0.05`, `seed = 1`).
