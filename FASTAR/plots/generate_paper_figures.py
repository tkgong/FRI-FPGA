from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from matplotlib.lines import Line2D


ROOT = Path(__file__).resolve().parent
OUTPUT_DIR = ROOT / "paper_ready"
OUTPUT_DIR.mkdir(parents=True, exist_ok=True)


DATA = {
    "128-bit": {
        "D": {
            "label": "FASTAR-D",
            "short": "D",
            "platform": "Virtex",
            "lut": 678046,
            "ff": 130846,
            "bram": 84,
            "uram": 514,
            "dsp": 241,
            "freq": 158,
            "lat_s": 0.17,
            "power_w": 26.5,
            "speedup_cpu": 25.7,
        },
        "M": {
            "label": "FASTAR-M",
            "short": "M",
            "platform": "Zynq",
            "lut": 327257,
            "ff": 79576,
            "bram": 63,
            "uram": 64,
            "dsp": 161,
            "freq": 137,
            "lat_s": 0.42,
            "power_w": 10.1,
            "speedup_cpu": 10.4,
        },
        "E": {
            "label": "FASTAR-E",
            "short": "E",
            "platform": "Kintex",
            "lut": 99968,
            "ff": 88671,
            "bram": 1056,
            "uram": 0,
            "dsp": 161,
            "freq": 91,
            "lat_s": 1.36,
            "power_w": 3.4,
            "speedup_cpu": 3.2,
        },
    },
    "BN254": {
        "D": {
            "label": "FASTAR-D",
            "short": "D",
            "platform": "Virtex",
            "lut": 764597,
            "ff": 216658,
            "bram": 88,
            "uram": 512,
            "dsp": 1338,
            "freq": 143,
            "lat_s": 0.194,
            "power_w": 29.6,
            "speedup_icicle": 1.69,
            "speedup_airfri": 3.50,
        },
        "M": {
            "label": "FASTAR-M",
            "short": "M",
            "platform": "Zynq",
            "lut": 372960,
            "ff": 94537,
            "bram": 72,
            "uram": 64,
            "dsp": 676,
            "freq": 125,
            "lat_s": 0.511,
            "power_w": 11.2,
            "speedup_icicle": 0.64,
            "speedup_airfri": 1.31,
        },
        "E": {
            "label": "FASTAR-E",
            "short": "E",
            "platform": "Kintex",
            "lut": 169468,
            "ff": 173335,
            "bram": 1072,
            "uram": 0,
            "dsp": 901,
            "freq": 89,
            "lat_s": 2.440,
            "power_w": 5.8,
            "speedup_icicle": 0.13,
            "speedup_airfri": 0.27,
        },
    },
}


DEVICE_CAPACITY = {
    "D": {"lut": 1303680, "ff": 2607360, "bram": 4032, "uram": 960, "dsp": 9024},
    "M": {"lut": 522720, "ff": 1045440, "bram": 1968, "uram": 128, "dsp": 1968},
    "E": {"lut": 274080, "ff": 548160, "bram": 1824, "uram": None, "dsp": 2520},
}


TIER_INFO = {
    "D": {"channels": 7, "color": "#1b5e20", "marker": "o"},
    "M": {"channels": 5, "color": "#ef6c00", "marker": "s"},
    "E": {"channels": 1, "color": "#b71c1c", "marker": "^"},
}


FIELD_INFO = {
    "128-bit": {"color": "#1565c0", "hatch": ""},
    "BN254": {"color": "#6a1b9a", "hatch": "//"},
}


def setup_style():
    plt.style.use("default")
    plt.rcParams.update(
        {
            "font.family": "serif",
            "font.serif": ["Times New Roman", "Times", "DejaVu Serif"],
            "font.size": 8,
            "axes.labelsize": 8,
            "axes.titlesize": 8.5,
            "legend.fontsize": 7,
            "xtick.labelsize": 7,
            "ytick.labelsize": 7,
            "axes.linewidth": 0.8,
            "lines.linewidth": 1.3,
            "pdf.fonttype": 42,
            "ps.fonttype": 42,
        }
    )


def save(fig, stem: str):
    fig.savefig(OUTPUT_DIR / f"{stem}.pdf", bbox_inches="tight", pad_inches=0.02)
    fig.savefig(OUTPUT_DIR / f"{stem}.png", dpi=400, bbox_inches="tight", pad_inches=0.02)
    plt.close(fig)


def style_axes(ax, ygrid=True):
    ax.spines["top"].set_visible(False)
    ax.spines["right"].set_visible(False)
    if ygrid:
        ax.grid(axis="y", color="#d0d0d0", linewidth=0.5)
    else:
        ax.grid(color="#d0d0d0", linewidth=0.5)
    ax.set_axisbelow(True)


def add_tier_labels(ax, xs, ys, tiers, xoff=3, yoff=3):
    for x, y, tier in zip(xs, ys, tiers):
        ax.annotate(tier, (x, y), textcoords="offset points", xytext=(xoff, yoff), fontsize=7)


def make_perf_tradeoff():
    fig, axes = plt.subplots(1, 2, figsize=(7.1, 2.6))

    ax = axes[0]
    for field in ["128-bit", "BN254"]:
        xs = [DATA[field][tier]["power_w"] for tier in ["D", "M", "E"]]
        ys = [DATA[field][tier]["lat_s"] for tier in ["D", "M", "E"]]
        for tier, x, y in zip(["D", "M", "E"], xs, ys):
            ax.scatter(
                x,
                y,
                s=34,
                color=FIELD_INFO[field]["color"],
                marker=TIER_INFO[tier]["marker"],
                edgecolor="black",
                linewidth=0.5,
                zorder=3,
            )
        add_tier_labels(ax, xs, ys, ["D", "M", "E"])
    ax.set_xlabel("Power (W)")
    ax.set_ylabel("Latency (s)")
    ax.set_yscale("log")
    ax.set_title("(a) Latency-Power Tradeoff")
    style_axes(ax, ygrid=False)

    ax = axes[1]
    xs = [DATA["128-bit"][tier]["power_w"] for tier in ["D", "M", "E"]]
    ys = [DATA["128-bit"][tier]["speedup_cpu"] for tier in ["D", "M", "E"]]
    ax.plot(xs, ys, color=FIELD_INFO["128-bit"]["color"], marker="o", markersize=4, label="vs. CPU (128-bit)")

    xs_bn = [DATA["BN254"][tier]["power_w"] for tier in ["D", "M", "E"]]
    ys_bn = [DATA["BN254"][tier]["speedup_airfri"] for tier in ["D", "M", "E"]]
    ax.plot(xs_bn, ys_bn, color=FIELD_INFO["BN254"]["color"], marker="s", markersize=4, label="vs. Air-FRI (BN254)")
    add_tier_labels(ax, xs, ys, ["D", "M", "E"])
    add_tier_labels(ax, xs_bn, ys_bn, ["D", "M", "E"], xoff=3, yoff=-10)
    ax.set_xlabel("Power (W)")
    ax.set_ylabel("Speedup")
    ax.set_title("(b) Performance per Watt")
    style_axes(ax, ygrid=True)
    ax.legend(frameon=False, loc="upper right")

    marker_legend = [
        Line2D([0], [0], marker="o", color="none", markerfacecolor="white", markeredgecolor="black", markersize=5, label="Datacenter (D)"),
        Line2D([0], [0], marker="s", color="none", markerfacecolor="white", markeredgecolor="black", markersize=5, label="Mid-tier (M)"),
        Line2D([0], [0], marker="^", color="none", markerfacecolor="white", markeredgecolor="black", markersize=5, label="Edge (E)"),
    ]
    fig.legend(handles=marker_legend, frameon=False, ncol=3, loc="upper center", bbox_to_anchor=(0.5, 1.08))
    fig.tight_layout(pad=0.7, w_pad=1.2)
    save(fig, "paper_perf_tradeoff")


def make_normalized_resources():
    metrics = ["lut", "ff", "bram", "uram", "dsp"]
    labels = ["LUT", "FF", "BRAM", "URAM", "DSP"]
    x = np.arange(len(metrics))
    width = 0.36

    fig, axes = plt.subplots(1, 2, figsize=(7.1, 2.7), sharey=True)
    for ax, field in zip(axes, ["128-bit", "BN254"]):
        for idx, tier in enumerate(["D", "M", "E"]):
            vals = []
            for metric in metrics:
                cap = DEVICE_CAPACITY[tier][metric]
                used = DATA[field][tier][metric]
                vals.append(0 if cap in (None, 0) else 100.0 * used / cap)
            ax.bar(
                x + (idx - 1) * width / 1.2,
                vals,
                width=width / 1.2,
                color=TIER_INFO[tier]["color"],
                edgecolor="black",
                linewidth=0.4,
                label=DATA[field][tier]["label"],
            )
        ax.set_xticks(x)
        ax.set_xticklabels(labels)
        ax.set_title(field)
        ax.set_ylim(0, 80)
        style_axes(ax, ygrid=True)
    axes[0].set_ylabel("Normalized utilization (%)")
    axes[1].legend(frameon=False, loc="upper right")
    fig.tight_layout(pad=0.6, w_pad=0.8)
    save(fig, "paper_normalized_resources")


def make_field_overhead():
    metrics = [
        ("lat_s", "Latency", 1.0),
        ("freq", "Fmax", 1.0),
        ("dsp", "DSP", 1.0),
        ("lut", "LUT", 1.0),
    ]
    x = np.arange(len(metrics))
    width = 0.22

    fig, ax = plt.subplots(figsize=(3.45, 2.45))
    for idx, tier in enumerate(["D", "M", "E"]):
        ratios = []
        for metric, _, _ in metrics:
            base = DATA["128-bit"][tier][metric]
            bn = DATA["BN254"][tier][metric]
            ratios.append(bn / base)
        ax.bar(
            x + (idx - 1) * width,
            ratios,
            width=width,
            color=TIER_INFO[tier]["color"],
            edgecolor="black",
            linewidth=0.4,
            label=DATA["128-bit"][tier]["label"],
        )
    ax.axhline(1.0, color="black", linewidth=0.8)
    ax.set_xticks(x)
    ax.set_xticklabels([name for _, name, _ in metrics])
    ax.set_ylabel("BN254 / 128-bit")
    ax.set_title("Field-Width Overhead")
    style_axes(ax, ygrid=True)
    ax.legend(frameon=False, loc="upper left")
    fig.tight_layout(pad=0.4)
    save(fig, "paper_field_overhead")


def make_memory_scaling():
    fig, axes = plt.subplots(1, 2, figsize=(7.1, 2.6))

    ax = axes[0]
    for field in ["128-bit", "BN254"]:
        xs = [TIER_INFO[tier]["channels"] for tier in ["E", "M", "D"]]
        ys = [DATA[field][tier]["lat_s"] for tier in ["E", "M", "D"]]
        ax.plot(xs, ys, color=FIELD_INFO[field]["color"], marker="o", markersize=4, label=field)
        add_tier_labels(ax, xs, ys, ["E", "M", "D"])
    ax.set_xlabel("External memory channels")
    ax.set_ylabel("Latency (s)")
    ax.set_yscale("log")
    ax.set_xticks([1, 5, 7])
    ax.set_title("(a) Impact of Memory Parallelism")
    style_axes(ax, ygrid=False)
    ax.legend(frameon=False, loc="upper right")

    ax = axes[1]
    tiers = ["D", "M", "E"]
    xpos = np.arange(len(tiers))
    width = 0.32
    lat_128 = [DATA["128-bit"][tier]["lat_s"] for tier in tiers]
    lat_bn = [DATA["BN254"][tier]["lat_s"] for tier in tiers]
    ax.bar(xpos - width / 2, lat_128, width=width, color=FIELD_INFO["128-bit"]["color"], edgecolor="black", linewidth=0.4, label="128-bit")
    ax.bar(xpos + width / 2, lat_bn, width=width, color=FIELD_INFO["BN254"]["color"], edgecolor="black", linewidth=0.4, label="BN254")
    ax.set_xticks(xpos)
    ax.set_xticklabels([DATA["128-bit"][tier]["label"] for tier in tiers])
    ax.set_ylabel("Latency (s)")
    ax.set_yscale("log")
    ax.set_title("(b) Latency by Tier and Field")
    style_axes(ax, ygrid=False)
    ax.legend(frameon=False, loc="upper left")

    fig.tight_layout(pad=0.7, w_pad=1.0)
    save(fig, "paper_memory_scaling")


def make_resource_mix():
    metrics = ["BRAM", "URAM", "DSP"]
    fig, ax = plt.subplots(figsize=(3.45, 2.45))
    tiers = ["D", "M", "E"]
    x = np.arange(len(tiers))
    width = 0.22
    for idx, field in enumerate(["128-bit", "BN254"]):
        vals = []
        for tier in tiers:
            bram = 0 if DEVICE_CAPACITY[tier]["bram"] in (0, None) else DATA[field][tier]["bram"] / DEVICE_CAPACITY[tier]["bram"]
            uram_cap = DEVICE_CAPACITY[tier]["uram"]
            uram = 0 if uram_cap in (0, None) else DATA[field][tier]["uram"] / uram_cap
            dsp = 0 if DEVICE_CAPACITY[tier]["dsp"] in (0, None) else DATA[field][tier]["dsp"] / DEVICE_CAPACITY[tier]["dsp"]
            vals.append((bram + uram + dsp) / 3.0 * 100.0)
        ax.bar(
            x + (idx - 0.5) * width,
            vals,
            width=width,
            color=FIELD_INFO[field]["color"],
            edgecolor="black",
            linewidth=0.4,
            label=field,
        )
    ax.set_xticks(x)
    ax.set_xticklabels([DATA["128-bit"][tier]["label"] for tier in tiers])
    ax.set_ylabel("Avg. normalized BRAM/URAM/DSP (%)")
    ax.set_title("On-Chip Resource Pressure")
    style_axes(ax, ygrid=True)
    ax.legend(frameon=False, loc="upper left")
    fig.tight_layout(pad=0.4)
    save(fig, "paper_onchip_pressure")


def main():
    setup_style()
    make_perf_tradeoff()
    make_normalized_resources()
    make_field_overhead()
    make_memory_scaling()
    make_resource_mix()
    print(f"Generated paper-ready figures in: {OUTPUT_DIR}")


if __name__ == "__main__":
    main()
