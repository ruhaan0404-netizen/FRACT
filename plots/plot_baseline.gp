# Usage: gnuplot -e "input='results/baseline_summary.dat'; output='results/baseline_ttc.png'" plots/plot_baseline.gp
# Expected whitespace-separated columns: target aflpp_med libfuzzer_med
set terminal pngcairo size 860,480 noenhanced font "Sans,11"
set output output

set title "Baseline Median Time to First Crash (lower is faster; timeouts: 30s toy, 20s FTS)"
set ylabel "Median time to first crash (s)"
set style data histograms
set style histogram cluster gap 1
set style fill solid 0.8 border -1
set boxwidth 0.8
set grid ytics
set yrange [0:35]
set xtics rotate by -15

plot input using 2:xtic(1) title "AFL++" lc rgb "#dd6b20", \
     "" using 3 title "libFuzzer" lc rgb "#2b6cb0"
