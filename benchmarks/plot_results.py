"""Build comparison plots from the raw search trials."""

import csv
import sys
from collections import defaultdict
from pathlib import Path
from statistics import median

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt

source = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("benchmarks/results/search.csv")
with source.open(encoding="utf-8", newline="") as file:
    rows = list(csv.DictReader(file))

styles = [("Dijkstra", "Дейкстра", "#156594", "o"), ("A*", "A*", "#cc501d", "D")]
names = {"Path": "Цепь", "Cycle": "Цикл", "Star": "Звезда", "Wheel": "Колесо",
         "Complete": "Полный", "Grid": "Решётка", "Random": "Случайный",
         "RandomConnected": "Сильно связный"}
metrics = [("time_ms", "Время поиска, мс"), ("expanded_vertices", "Раскрыто вершин")]


def plot(experiment, title, topologies=(None,)):
    fig, axes = plt.subplots(len(topologies), 2, figsize=(12, 4.6 * len(topologies)),
                             squeeze=False, layout="constrained")
    fig.suptitle(title, fontsize=16, fontweight="bold", color="#193347")
    for panels, topology in zip(axes, topologies):
        for ax, (metric, label) in zip(panels, metrics):
            for algorithm, legend, color, marker in styles:
                # group repeated searches at each x coordinate before taking the median
                values = defaultdict(list)
                for row in rows:
                    if row["experiment"] != experiment or row["algorithm"] != algorithm:
                        continue
                    if topology and row["topology"] != topology:
                        continue
                    if experiment == "topology":
                        x = names[row["topology"]]
                    elif experiment == "density":
                        x = 100 * float(row["density"])
                    else:
                        x = int(row["vertices"])
                    values[x].append(float(row[metric]))

                points = [median(samples) for samples in values.values()]
                # separate categories with dots since there is no order between topologies
                if experiment == "topology":
                    ax.scatter(points, list(values), label=legend, edgecolor=color, marker=marker,
                               facecolor="none" if marker == "o" else color,
                               s=105 if marker == "o" else 30, linewidth=1.7)
                else:
                    ax.plot(list(values), points, label=legend, color=color, marker=marker, lw=2)

            prefix = names[topology] + "  ·  " if topology else ""
            ax.set_title(prefix + label, pad=12)
            if experiment == "topology":
                ax.set_xscale("log")
                ax.set_xlabel("Логарифмическая шкала")
                ax.margins(y=0.12)
            elif experiment == "density":
                ax.set_xlabel("Фактическая плотность дуг, %")
                ax.set_ylim(bottom=0)
            else:
                # logarithmic axes keep both small and large cases visible
                ax.set_xscale("log")
                ax.set_yscale("log")
                ax.set_xlabel("Число вершин  ·  обе шкалы логарифмические")
            ax.grid(alpha=0.22)
            ax.set_axisbelow(True)
            ax.spines[["top", "right"]].set_visible(False)
            if experiment == "topology":
                ax.legend(frameon=False, loc="upper center", bbox_to_anchor=(0.5, -0.15), ncol=2)
            else:
                ax.legend(frameon=False)
    fig.savefig(source.with_name(experiment + ".png"), dpi=155)
    plt.close(fig)


plot("size", "Решётка  /  путь вдоль средней строки")
plot("density", "Случайный граф  /  500 вершин")
plot("topology", "Восемь топологий  /  400 вершин")
plot("large", "Большие графы  /  от первой вершины к последней", ("Grid", "RandomConnected"))
