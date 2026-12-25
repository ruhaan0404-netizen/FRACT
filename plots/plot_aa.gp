# Usage: gnuplot -e "input='results/aa_splits.csv'; output='results/aa_pvalues.png'" plots/plot_aa.gp
set datafile separator ","
set terminal pngcairo size 800,480 enhanced font "Sans,11"
set output output

set title "A/A Test: Mann-Whitney p-value Distribution (1000 Random Splits)"
set xlabel "p-value bin (width = 0.05)"
set ylabel "Count of splits"
set xrange [0:1]
set yrange [0:*]
set grid ytics
set boxwidth 0.045
set style fill solid 0.7 border -1

binwidth = 0.05
bin(x, width) = width * floor(x / width) + width / 2.0

plot input skip 1 using (bin($9, binwidth)):(1.0) smooth freq with boxes lc rgb "#2b6cb0" title "Observed splits", \
     50 with lines lw 2 dt 2 lc rgb "#c53030" title "Expected uniform (5% per bin = 50)"
