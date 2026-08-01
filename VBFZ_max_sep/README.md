# VBFZ_max_sep — maximal theoretical separation of VBF vs QCD Z boson production

## Introduction

At the <a href="https://home.cern/science/accelerators/large-hadron-collider">LHC</a>, a
<a href="https://en.wikipedia.org/wiki/Z_boson">Z boson</a> can be produced in (at least) two
completely different ways that nonetheless can look similar in a detector:

* **Electroweak (VBF) production**: two quarks in the colliding protons each radiate a weak
  boson, the two weak bosons fuse into a Z (<a href="https://en.wikipedia.org/wiki/Vector_boson_fusion">vector boson fusion</a>),
  and the two quarks continue forward, becoming two well-separated, forward jets with a large
  dijet mass. No color is exchanged between the two quarks: this is a **color-singlet**
  interaction.
* **Strong (QCD) production**: a Z boson is radiated off ordinary QCD dijet production. The two
  jets are color-connected to each other (and to the beam remnants), giving a different
  kinematic and color-flow pattern than VBF, on average.

Both processes give the same final state — a Z boson plus (at least) two jets — so an
experimentalist cannot tell them apart event-by-event, only statistically, by exploiting the
differences in the *distribution* of kinematic and substructure observables (dijet mass, jet
rapidities, color-flow variables, ...).

This project asks a more fundamental question than "how good is the current LHC analysis
technique?": **what is the best that could ever be done, in principle?** If you had access to
every last piece of kinematic information the Monte Carlo generator produces (all jets, every
particle inside every jet, ...) and an arbitrarily powerful classifier, how well could you
separate VBF-Z from QCD-Z events? This defines the **maximal theoretical separation** —
an upper bound on what any real analysis (limited by detector resolution, pileup, a finite
choice of variables, etc.) could ever achieve. It tells you how much room for improvement is
left, and it is a very good target to aim for in a first LHC-phenomenology project.

## Data samples

Two Monte Carlo samples, both produced with the <a href="https://herwig.hepforge.org">Herwig 7</a>
event generator (matrix element + parton shower + hadronization) at a proton-proton
center-of-mass energy of <span>&#8730; s</span> = 13.6 TeV (LHC Run 3 conditions), in the
`Z &rarr; &nu;&nu;` (invisible) decay channel:

| Sample | Process | File | Cross section &sigma; (pb) |
|---|---|---|---|
| Signal | Z via VBF (electroweak) | [`VBFZ_herwig.h5`](https://theofil.web.cern.ch/files/christos/VBFZ_herwig.h5) | 1.099 &plusmn; 0.00126 |
| Background | Z + jj via QCD (strong) | [`QCDZjj_herwig.h5`](https://theofil.web.cern.ch/files/christos/QCDZjj_herwig.h5) | 340.2 &plusmn; 0.316 |

Notice that the QCD background cross section is **over 300 times larger** than the VBF signal
one — this is the "needle in a haystack" that makes VBF-Z measurements hard, and precisely why a
good separation technique matters.

Each sample started as **1,000,000 generated events** (before any selection). To keep the
downloadable files small, a **dijet pre-selection** was applied before writing the HDF5 files
(the same selection used throughout the parent analysis, see `makefriends.cpp`):

1. at least 2 anti-k<sub>T</sub> (R = 0.4) jets with p<sub>T</sub> > 30 GeV and |&eta;| < 3.0
2. the two leading jets in opposite &eta; hemispheres (&eta;<sub>0</sub> &times; &eta;<sub>1</sub> < 0)
3. dijet invariant mass m<sub>jj</sub> > 0 (i.e. no explicit mass cut — just requires the two
   leading jets to form a valid pair)

Events failing this selection are **not** written to the HDF5 file at all. After this
pre-selection:

| Sample | N (generated) | N (after pre-selection) | Selection efficiency |
|---|---:|---:|---:|
| `VBFZ_herwig.h5` | 1,000,000 | 378,566 | 37.9% |
| `QCDZjj_herwig.h5` | 1,000,000 | 150,848 | 15.1% |

Every event still carries a per-event weight `kWeight` (see below) that restores the correct
**absolute** cross-section normalization — always use `kWeight`, never a plain (unweighted)
event count, when you turn these numbers into a physical rate or a histogram you intend to
interpret quantitatively.

## Looking inside the file: `h5ls`

The files are in <a href="https://www.hdfgroup.org/solutions/hdf5">HDF5</a> format. The
quickest way to see what is inside, from a terminal, is
<a href="https://docs.h5py.org">h5ls</a> (ships with the HDF5 tools; also available via
`pip install h5py` + your system's `hdf5-tools`, or `conda install hdf5`):

```bash
h5ls VBFZ_herwig.h5          # list all datasets and their shapes
h5ls -v VBFZ_herwig.h5       # add type, chunking, storage info
```

Every dataset has its first axis = event index (378,566 for `VBFZ_herwig.h5`, 150,848 for
`QCDZjj_herwig.h5`). What each entry stores:

| Dataset(s) | Shape (per event) | Meaning |
|---|---|---|
| `kWeight` | scalar | event weight; multiply by luminosity to get expected event yield |
| `mjj`, `dYjj`, `dPhijj`, `ptjj` | scalar | dijet system: invariant mass, rapidity gap, azimuthal angle, p<sub>T</sub> of the 2 leading jets |
| `jetPt`, `jetEta`, `jetPhi`, `jetM` | `[3]` | kinematics of up to 3 leading jets (slots 0,1 = the two VBF/dijet-tag jets, randomly swapped; slot 2 = a possible 3rd, softer jet, zero if absent) |
| `jetNC` | `[3]` | number of reconstructed particles ("constituents") inside each jet |
| `jetPVM`, `jetPVA`, `jetSPVA` | `[3]` | the jet's <a href="https://arxiv.org/abs/1001.5027">pull vector</a>: magnitude, angle, and "signed" angle — a color-flow observable, larger/different for color-singlet (VBF) vs color-connected (QCD) jet pairs |
| `jcsPt`, `jcsDEta`, `jcsDEtaRaw`, `jcsDPhi`, `jcsM`, `jcsW` | `[3, 80]` | per-particle info for up to 80 constituents of each jet: transverse momentum, position relative to the jet axis (&Delta;&eta;, &Delta;&phi;), mass, and pull weight; zero-padded past the true constituent count |
| `leadJetIndex` | scalar | which of slots 0/1 was the harder jet before the random swap |
| `bosonM`, `bosonY`, `bosonEta`, `bosonPt`, `bosonPhi` | scalar | **generator-truth** Z 4-momentum (reconstructed from the two truth neutrinos) — not something a real detector could measure directly, but useful here to validate your analysis |
| `NNj_jet0`, `NNj_jet1`, `NNjB`, `NNjjBj` | scalar | scores of neural networks already trained in a related study, for reference/benchmarking only |

## The exercise

A suggested path, roughly in order of increasing sophistication — feel free to stop wherever
you like, or to explore your own ideas:

1. **Get familiar with the data.** Open both files with [h5py](https://docs.h5py.org) in
   Python, check the shapes match the table above, and plot `kWeight`-weighted histograms of a
   few variables (`mjj`, `dYjj`, `jetPt`) for signal vs background overlaid.
2. **Baseline: one variable at a time.** For each "classic" VBF-tag observable (`mjj`, `dYjj`,
   `dPhijj`, ...), compute a <a href="https://en.wikipedia.org/wiki/Receiver_operating_characteristic">ROC curve</a>
   and its AUC (area under curve) treating VBF as signal and QCD as background. Which single
   variable separates best?
3. **Combine variables.** Build a simple multivariate classifier (logistic regression, a
   boosted decision tree, or a small neural network — <a href="https://scikit-learn.org">scikit-learn</a>
   or <a href="https://pytorch.org">PyTorch</a> both work fine) using several high-level
   variables together (`mjj`, `dYjj`, `dPhijj`, `ptjj`, the pull-vector variables, ...). How
   much does the AUC improve over the best single variable?
4. **Push toward the theoretical maximum.** Now feed the classifier the full low-level
   information — the per-constituent arrays (`jcsPt`, `jcsDEta`, `jcsDPhi`, `jcsW`) for the two
   leading jets — instead of a handful of hand-picked summary numbers. This is the closest this
   project gets to the "maximal theoretical separation" defined above: how much further can you
   push the AUC, and does it appear to plateau?
5. **Sanity-check against existing benchmarks.** Compare your best AUC to what the pre-computed
   `NNj_jet0`/`NNj_jet1`/`NNjB`/`NNjjBj` scores already achieve in these same files. Did you do
   better, worse, or about the same — and can you explain why?

## Quick start (Python)

```python
import h5py
import numpy as np
import matplotlib.pyplot as plt

sig = h5py.File("VBFZ_herwig.h5", "r")
bkg = h5py.File("QCDZjj_herwig.h5", "r")

mjj_sig, w_sig = sig["mjj"][:], sig["kWeight"][:]
mjj_bkg, w_bkg = bkg["mjj"][:], bkg["kWeight"][:]

bins = np.linspace(0, 3000, 61)
plt.hist(mjj_sig, bins=bins, weights=w_sig, density=True, histtype="step", label="VBF Z (signal)")
plt.hist(mjj_bkg, bins=bins, weights=w_bkg, density=True, histtype="step", label="QCD Z+jj (background)")
plt.xlabel(r"$m_{jj}$ [GeV]")
plt.ylabel("normalized to unit area")
plt.legend()
plt.savefig("mjj_signal_vs_background.png")
```

## References

* <a href="https://en.wikipedia.org/wiki/Vector_boson_fusion">Vector boson fusion</a> (Wikipedia)
* <a href="https://en.wikipedia.org/wiki/Z_boson">Z boson</a> (Wikipedia)
* Gallicchio & Schwartz, <a href="https://arxiv.org/abs/1001.5027">"Seeing in Color: Jet Superstructure"</a> — the jet pull-vector observable used in `jetPVA`/`jetSPVA`/`jetPVM`
* <a href="https://herwig.hepforge.org">Herwig 7</a> event generator
* <a href="https://docs.h5py.org">h5py</a> documentation
