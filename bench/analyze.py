#!/usr/bin/env python3
"""Analisa os CSV gerados por run_bench.sh e produz tabelas, figuras e macros
LaTeX para o artigo.

Uso:  python3 analyze.py <pasta_com_csv> [<pasta_saida>]

Saidas (na pasta de saida, padrao ../relatorio):
  tabela_desempenho.tex   tabela com media, desvio padrao e IC 95%
  macros_resultados.tex   \\newcommand com os numeros citados no texto
  figs/fig_latencia.pdf   latencia media por leitura (barras + IC95)
  figs/fig_taxa.pdf       taxa de amostras T+UR por segundo
  figs/fig_cpu.pdf        ocupacao de CPU (processo e sistema)
  figs/fig_box.pdf        distribuicao da latencia media por repeticao
  resumo.csv              todas as estatisticas (para os slides)
"""
import glob
import os
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from scipy import stats

src = sys.argv[1] if len(sys.argv) > 1 else "resultados"
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "relatorio")
os.makedirs(os.path.join(out, "figs"), exist_ok=True)

df = pd.concat([pd.read_csv(f) for f in sorted(glob.glob(os.path.join(src, "*.csv")))], ignore_index=True)

LABEL = {
    "i2cdev_idle":    "i2c-dev\nsem carga",
    "sysfs_idle":     "driver (sysfs)\nsem carga",
    "i2cdev_load":    "i2c-dev\ncom carga",
    "sysfs_load":     "driver (sysfs)\ncom carga",
    "i2cdev16_idle":  "i2c-dev 16 ms\nsem carga",
}
ORDER = [c for c in LABEL if c in set(df.cfg)]
METRICS = ["lat_mean_us", "lat_p95_us", "lat_max_us", "taxa_hz", "cpu_proc_pct", "cpu_sys_pct", "amostra_mean_ms", "erros"]


def ci95(x):
    x = np.asarray(x, float)
    n = len(x)
    sd = x.std(ddof=1) if n > 1 else 0.0
    h = stats.t.ppf(0.975, n - 1) * sd / np.sqrt(n) if n > 1 else 0.0
    return x.mean(), sd, h


rows = []
for c in ORDER:
    d = df[df.cfg == c]
    row = {"cfg": c, "reps": len(d)}
    for m in METRICS:
        mean, sd, h = ci95(d[m])
        row[m + "_mean"], row[m + "_sd"], row[m + "_ci"] = mean, sd, h
    rows.append(row)
S = pd.DataFrame(rows).set_index("cfg")
S.to_csv(os.path.join(out, "resumo.csv"))

# ---- testes de hipotese (Welch) entre driver e i2c-dev, mesma carga -------
tests = {}
for load in ("idle", "load"):
    a, b = f"i2cdev_{load}", f"sysfs_{load}"
    if a in ORDER and b in ORDER:
        for m in ("lat_mean_us", "taxa_hz", "cpu_sys_pct"):
            t, p = stats.ttest_ind(df[df.cfg == a][m], df[df.cfg == b][m], equal_var=False)
            tests[(load, m)] = p


def num(x, d=2):
    return f"{x:.{d}f}".replace(".", ",")


# ---- tabela LaTeX ------------------------------------------------------------
NAME = {"i2cdev_idle": "i2c-dev, sem carga", "sysfs_idle": "Driver, sem carga",
        "i2cdev_load": "i2c-dev, com carga", "sysfs_load": "Driver, com carga",
        "i2cdev16_idle": "i2c-dev (16 ms), sem carga"}
L = [r"\begin{table}[ht]", r"\centering",
     r"\caption{Resultados da avaliação de desempenho (média $\pm$ IC de 95\% sobre as repetições; lat. = latência por leitura).}",
     r"\label{tab:desempenho}", r"\small",
     r"\begin{tabular}{lcccc}", r"\hline",
     r"\textbf{Configuração} & \textbf{Lat. (ms)} & \textbf{Lat. p95 (ms)} & \textbf{Taxa (Hz)} & \textbf{CPU sist. (\%)} \\ \hline"]
for c in ORDER:
    r = S.loc[c]
    L.append(f"{NAME[c]} & {num(r.lat_mean_us_mean/1e3)} $\\pm$ {num(r.lat_mean_us_ci/1e3)} & "
             f"{num(r.lat_p95_us_mean/1e3)} $\\pm$ {num(r.lat_p95_us_ci/1e3)} & "
             f"{num(r.taxa_hz_mean)} $\\pm$ {num(r.taxa_hz_ci)} & "
             f"{num(r.cpu_sys_pct_mean,1)} $\\pm$ {num(r.cpu_sys_pct_ci,1)} \\\\")
L += [r"\hline", r"\end{tabular}", r"\end{table}"]
open(os.path.join(out, "tabela_desempenho.tex"), "w").write("\n".join(L) + "\n")

# ---- macros para citar numeros no texto ---------------------------------------
M = []
KEY = {"i2cdev_idle": "UI", "sysfs_idle": "DI", "i2cdev_load": "UL", "sysfs_load": "DL", "i2cdev16_idle": "UQ"}
for c in ORDER:
    k, r = KEY[c], S.loc[c]
    M += [f"\\newcommand{{\\lat{k}}}{{{num(r.lat_mean_us_mean/1e3)}}}",
          f"\\newcommand{{\\latci{k}}}{{{num(r.lat_mean_us_ci/1e3)}}}",
          f"\\newcommand{{\\pc{k}}}{{{num(r.lat_p95_us_mean/1e3)}}}",
          f"\\newcommand{{\\mx{k}}}{{{num(r.lat_max_us_mean/1e3)}}}",
          f"\\newcommand{{\\taxa{k}}}{{{num(r.taxa_hz_mean)}}}",
          f"\\newcommand{{\\cpup{k}}}{{{num(r.cpu_proc_pct_mean,2)}}}",
          f"\\newcommand{{\\cpus{k}}}{{{num(r.cpu_sys_pct_mean,1)}}}",
          f"\\newcommand{{\\amostra{k}}}{{{num(r.amostra_mean_ms_mean,1)}}}"]
if "i2cdev_idle" in ORDER:
    r = S.loc["i2cdev_idle"]
    M += [f"\\newcommand{{\\wrUI}}{{{num(r.wr_us_mean if 'wr_us_mean' in r else df[df.cfg=='i2cdev_idle'].wr_us.mean(),0)}}}",
          f"\\newcommand{{\\rdUI}}{{{num(df[df.cfg=='i2cdev_idle'].rd_us.mean(),0)}}}"]
M.append(f"\\newcommand{{\\nrep}}{{{int(S.reps.min())}}}")
M.append(f"\\newcommand{{\\namostras}}{{{int(df.n.iloc[0])}}}")
for (load, m), p in tests.items():
    M.append(f"\\newcommand{{\\p{m.split('_')[0]}{load}}}{{{('<0,001' if p < 1e-3 else num(p,3))}}}")
open(os.path.join(out, "macros_resultados.tex"), "w").write("\n".join(M) + "\n")

# ---- figuras (escala de cinza, adequada a impressao) ------------------------------
GREY = ["#4d4d4d", "#a6a6a6", "#4d4d4d", "#a6a6a6", "#d9d9d9"]
HATCH = ["", "//", "", "//", ".."]
x = np.arange(len(ORDER))
xl = [LABEL[c] for c in ORDER]


def bars(metric, ylabel, fname, scale=1.0, title=None):
    fig, ax = plt.subplots(figsize=(5.2, 3.0))
    ax.bar(x, [S.loc[c, metric + "_mean"] / scale for c in ORDER],
           yerr=[S.loc[c, metric + "_ci"] / scale for c in ORDER], capsize=3,
           color=[GREY[i] for i in range(len(ORDER))], hatch=None, edgecolor="black")
    for i, b in enumerate(ax.patches):
        b.set_hatch(HATCH[i])
    ax.set_xticks(x)
    ax.set_xticklabels(xl, fontsize=7)
    ax.set_ylabel(ylabel)
    ax.grid(axis="y", alpha=.3)
    fig.tight_layout()
    fig.savefig(os.path.join(out, "figs", fname))
    plt.close(fig)


bars("lat_mean_us", "Latência por leitura (ms)", "fig_latencia.pdf", 1e3)
bars("taxa_hz", "Amostras T+UR por segundo (Hz)", "fig_taxa.pdf")

fig, ax = plt.subplots(figsize=(5.2, 3.0))
w = 0.38
ax.bar(x - w/2, [S.loc[c, "cpu_proc_pct_mean"] for c in ORDER], w, yerr=[S.loc[c, "cpu_proc_pct_ci"] for c in ORDER],
       capsize=3, color="#4d4d4d", edgecolor="black", label="Processo (utime+stime)")
ax.bar(x + w/2, [S.loc[c, "cpu_sys_pct_mean"] for c in ORDER], w, yerr=[S.loc[c, "cpu_sys_pct_ci"] for c in ORDER],
       capsize=3, color="#d9d9d9", edgecolor="black", hatch="//", label="Sistema (/proc/stat)")
ax.set_xticks(x)
ax.set_xticklabels(xl, fontsize=7)
ax.set_ylabel("Ocupação de CPU (%)")
ax.legend(fontsize=7)
ax.grid(axis="y", alpha=.3)
fig.tight_layout()
fig.savefig(os.path.join(out, "figs", "fig_cpu.pdf"))
plt.close(fig)

fig, ax = plt.subplots(figsize=(5.2, 3.0))
ax.boxplot([df[df.cfg == c].lat_mean_us / 1e3 for c in ORDER], tick_labels=xl, showfliers=True)
ax.tick_params(axis="x", labelsize=7)
ax.set_ylabel("Latência média por repetição (ms)")
ax.grid(axis="y", alpha=.3)
fig.tight_layout()
fig.savefig(os.path.join(out, "figs", "fig_box.pdf"))
plt.close(fig)


print(S[[c for c in S.columns if c.endswith("_mean")]].round(3).T)
print("p-valores (Welch):", tests)
print("Arquivos gerados em", os.path.abspath(out))
