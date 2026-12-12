# Dileptons 13 TeV

ATLAS 

https://theofil.web.cern.ch/files/dileptons/skim/

## 1. Download the data
ATLAS Open Data, 2015 + 2016, √s = 13 TeV, 36.65 fb⁻¹: data and MC events with at least two leptons, in a flat ROOT
tree `events`. Run in this folder (public, no login needed):
```
curl -O https://theofil.web.cern.ch/files/dileptons/skim.tar.gz     # 435 MB; or: wget <same URL>
tar xzf skim.tar.gz
```
This gives the folder `skim/`, one file per sample (it also holds `index.php`, the web listing, which is not needed):

| file | sample |
|---|---|
| `data.root` | 2015 + 2016 data |
| `dy.root` | Drell–Yan Z/γ* → ee, μμ, ττ (m_ℓℓ > 10 GeV) |
| `ttbar.root` | tt̄ (at least one leptonic W) |
| `single_top.root` | single top (s-channel, t-channel, tW) |
| `vv.root` | dibosons (WW, WZ, ZZ) |
| `wjets.root` | W + jets |

The files hold every 128th event of the full sample (2,418,501 events in all). Data and MC are thinned alike, so
the MC weights are unchanged:
- data and MC are directly comparable;
- the files correspond to 36.65 / 128 = 0.286 fb⁻¹;
- full-luminosity yields are 128 × the yields of these files.

Each MC event carries its weight in the branch `kWeight` (= 1 for data). The header of `example/makePlot.C`
describes the content of the files.

## 2. Run the example
`example/makePlot.C` plots the leading-lepton pT in μμ events, data vs the stacked MC. It needs ROOT 6 (tested with
6.34; on lxplus: `source /cvmfs/sft.cern.ch/lcg/views/LCG_107/x86_64-el9-gcc13-opt/setup.sh`).

1. In `example/makePlot.C`, point the input folder to the unpacked files: replace the line `string path = …` (line 80)
   with
   ```
   string path = "../skim/";   // must end with /
   ```
2. Run it:
   ```
   cd example
   root makePlot.C
   ```
   It takes about 15 s and writes `LeadLepPt.png` and `LeadLepPt.pdf`. The yields it prints should be
   Data 177550, MC 191621, Data/MC = 0.927. The warning "Histograms with a negative minimum" comes from negative MC
   weights in W + jets and is harmless.

The header of `makePlot.C` also shows how to compile it (`root makePlot.C++`, or g++).
