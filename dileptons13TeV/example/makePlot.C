// based on makePlot.C written by Konstantinos Theofilatos 27.11.2022 (github.com/theofil/I2TheTerascale, code/C)
// adapted 11.12.2026 to the ATLAS Open Data dilepton slim ntuples (2015+2016 data, 36.65 fb^-1, and MC)
//
// Default way to run this is as ROOT script, running this from the command line
//
//    root makePlot.C
//
// --- other options
//
// a) compile it with ACLiC use
//      root makePlot.C++
//
// b) compile with g++ (the main() at the end of this file is used only then) and run it
//      g++  makePlot.C -o makePlot.exe `root-config --glibs --cflags`
//      ./makePlot.exe
//
// ROOT on lxplus:  source /cvmfs/sft.cern.ch/lcg/views/LCG_107/x86_64-el9-gcc13-opt/setup.sh
//
// The input files are read from the folder `path` below, one file per sample (how they are made: README.md):
//   merged/  all events (309.5M, 57 GB)
//   skim     every 128th event of each merged file (0.44 GB), in ~/www/files/dileptons/skim/: a quick, uniform
//            subset; yields are 1/128 of the full
// Each file has a TTree "events" with one entry per event: leptons (lep*[nleps]) and jets (jet*[njets]) sorted by
// decreasing pT, units GeV. MC events carry the weight kWeight (= 1 for data): generator weight, cross section x
// luminosity normalisation, pile-up, and the scale factors for electrons Tight + TightIso, muons Medium + TightIso,
// the single-lepton triggers, b-tagging and JVT.
// DY = Z->ee, Z->mumu and Z->tautau (m > 40 GeV and 10 < m < 40 GeV), VV = all dibosons. The branch dsid says which
// MC dataset an event comes from (e.g. WZ in vv.root: dsid 700489, 700492, 700601, 700604), and the tree "samples"
// of each MC file has, per dsid, the cross section and the number of generated events and sum of weights before
// any selection (for selection efficiencies).
//
// This program produces a histogram of the leading-lepton pT in mumu events (LeadLepPt.png, LeadLepPt.pdf)
// as well as the output below (merged/, fraction = 1: ~5 min with ACLiC on lxplus)
//
// Data :  22738384.0 ± 4768.5
// MC   :  24322261.5 ± 10807.6
// Data/MC = 0.935
// ###########################
// DY :  24096888.2 ± 10800.0
// TTbar :  155065.2 ± 282.0
// Single top :  15070.6 ± 87.1
// VV :  54586.9 ± 271.6
// WJets :  650.6 ± 47.8

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <stdio.h>
#include <string>
#include <vector>

#include <TROOT.h>
#include <TFile.h>
#include <TH1D.h>
#include "TLegend.h"
#include "TLegendEntry.h"
#include "THStack.h"
#include "TCanvas.h"
#include "TTree.h"
#include "TStyle.h"
#include "TColor.h"
#include "TSystem.h"


using namespace std;

// book histogram
int nBins       = 50;
float xMin      = 0;
float xMax      = 250;
string plotName = "LeadLepPt"; // don't put special symbols and spaces here
string ylabel   = "events / 5 GeV";
string xlabel   = "leading lepton p_{T} [GeV]";
bool setLogy    = true; // log scale for y-axis

// configuration
const int nFiles = 6;
double fraction = 1; // fraction of events to process in each file (the first ones); double, because a float
                     // cannot hold event counts above 2^24 = 16.8M exactly (fraction*entries would be off by a few)
string path      = "/eos/home-t/theofil/work/atlas/dilepton/merged/"; // all events; must end with /
//string path    = "/eos/home-t/theofil/www/files/dileptons/skim/";   // every 128th event: quick, uniform subset
string files[]   = {"data.root", "dy.root", "ttbar.root", "single_top.root", "vv.root", "wjets.root"};
string labels[]  = {"Data", "DY", "TTbar", "Single top", "VV", "WJets"};
int fillColors[] = {kBlack, kAzure-9, kRed-7, kOrange-3, kViolet-9, kGray};
int lineColors[] = {kBlack, kAzure-9, kRed-7, kOrange-3, kViolet-9, kGray};

// pointers to TFile and TTrees
TFile *fp[nFiles];
TTree *events[nFiles];

// speed: reading every branch takes ~3-4 us/event (~20 min for all files), reading only the branches used
// in the event loop ~1 us/event (~5 min). A branch that is not read keeps the value 0, so if you use another
// variable in the event loop, add its branch to usedBranches (or set readAllBranches = true)
bool readAllBranches       = false;
vector<string> usedBranches = {"nleps", "lepPt", "lepID", "lepMediumID", "lepTightIso", "lepTriggerMatch", "HLT_mu1", "kWeight"};

// variables stored in the root tree, you can access them during the event loop
// array sizes must be at least the largest nleps and njets in any file (6 and 39)
UInt_t          runNum;          // run number (data) or 284500 (MC)
UInt_t          randRunNum;      // MC: random run number, says which year's conditions the event has; data: = runNum
ULong64_t       eventNum;
Bool_t          isData;
UInt_t          dsid;            // MC dataset id, 0 for data
Float_t         l1l2M;           // l1l2*: the system of the two leading leptons (0 if nleps < 2)
Float_t         l1l2Pt;
Float_t         l1l2Eta;
Float_t         l1l2Phi;
Float_t         l1l2DPhi;        // signed delta phi(l1, l2) in [-pi, pi]
Float_t         l1l2DR;          // delta R(l1, l2)
Int_t           nleps;           // stored leptons: electrons Loose ID, muons Medium ID, pT > 7 GeV
Float_t         lepPt[10];
Float_t         lepEta[10];
Float_t         lepPhi[10];
Float_t         lepM[10];
Short_t         lepID[10];       // PDG id: e- = 11, e+ = -11, mu- = 13, mu+ = -13
Float_t         lepIso[10];      // track isolation ptvarcone30 / pT
Float_t         lepCaloIso[10];  // calorimeter isolation topoetcone20 / pT
Bool_t          lepLooseID[10];
Bool_t          lepMediumID[10];
Bool_t          lepTightID[10];
Bool_t          lepLooseIso[10];
Bool_t          lepTightIso[10];
Float_t         lepD0Sig[10];
Float_t         lepZ0SinTheta[10];
Bool_t          lepTTVA[10];
Bool_t          lepTriggerMatch[10]; // matched to a single-lepton trigger
Int_t           njets;           // jets with pT > 20 GeV
Float_t         jetPt[50];
Float_t         jetEta[50];
Float_t         jetPhi[50];
Float_t         jetM[50];
Short_t         jetBTag[50];     // b-tag quantile (DL1dv01): >= 4 passes the 70% working point
Bool_t          jetJVT[50];
Bool_t          jetFJVT[50];
Float_t         corMET;          // calibrated missing transverse momentum
Float_t         corMETPhi;
Float_t         corMETSig;
Bool_t          HLT_e1;          // single-electron trigger fired
Bool_t          HLT_mu1;         // single-muon trigger fired
Bool_t          HLT_e1e2;        // dielectron trigger fired
Bool_t          HLT_mu1mu2;      // dimuon trigger fired
Bool_t          HLT_met;         // MET trigger fired
Bool_t          HLTmatch_e1;
Bool_t          HLTmatch_mu1;
Bool_t          HLTmatch_e1e2;
Bool_t          HLTmatch_mu1mu2;
Bool_t          HLTmatch_lep;
Bool_t          HLTmatch_dilep;
Float_t         kWeight;         // event weight (= 1 for data): mcWeight*lumiWeight*sfPU*sfElectron*sfMuon*sfTrigLep*sfBTag*sfJVT*sfFJVT
Float_t         mcWeight;
Float_t         lumiWeight;      // xsec * filtEff * kFactor * lumi / sumOfWeights
Float_t         sfPU;
Float_t         sfElectron;
Float_t         sfMuon;
Float_t         sfTrigLep;       // single-lepton trigger scale factor (used in kWeight)
Float_t         sfTrigMu;
Float_t         sfTrigEl;
Float_t         sfTrigDiMu;
Float_t         sfTrigDiEl;
Float_t         sfTrigMultiLep;  // dilepton trigger scale factor: use it instead of sfTrigLep with dilepton triggers
Float_t         sfBTag;
Float_t         sfJVT;
Float_t         sfFJVT;

// pointers to histograms, stack, canvas and legend
TH1D *histo[nFiles]; // TH1D, not TH1F: with ~10^7 events in a bin, float bin contents lose precision
THStack *hs;
TCanvas *can;
TLegend *leg;
TH1D   *h_mc; //last one is for the sum of all MCs


// setTDRStyle and init declared here, implemented in the end of this file
void setTDRStyle();
void init(TTree *events);


// store weighted event counts and their error
Double_t counts[nFiles+1]; // last is for all MCs summed
Double_t countsError[nFiles+1];

// this function is executed when running from prompt: root makePlot.C
void makePlot()
{
    // set style for the plots
    setTDRStyle();
    gStyle->SetOptTitle(0);

    // create histogram stack, legend and canvas, set style
    hs       = new THStack("hs","hs"); // histogram stack
    leg      = new TLegend(0.70, 0.52, 0.93, 0.92); // numbers indicate xMin, yMin, xMax, yMax of the legend box
    leg->SetBorderSize(0);
    can      = new TCanvas("can","can");

    // create histogram that will be the sum of all MCs
    h_mc = new TH1D("h_mc", "h_mc", nBins, xMin, xMax);
    h_mc->Sumw2();
    h_mc->SetFillColor(kWhite);
    h_mc->SetLineColor(kBlack);
    h_mc->SetLineWidth(2);
    h_mc->GetXaxis()->SetTitle(xlabel.c_str());
    h_mc->GetYaxis()->SetTitle(ylabel.c_str());

    if (!readAllBranches)
    {
        cout << "reading only the branches:";
        for (const string &name : usedBranches) cout << " " << name;
        cout << " (set readAllBranches = true to read all)" << endl;
    }

    // loop over files (samples) -- i index
    for(int i = 0; i < nFiles; ++i)
    {
        // open root file i, "get" the root ttree from inside
        string fileName = path + files[i];
        fp[i] = TFile::Open(fileName.c_str(), "READ");
        if (!fp[i] || fp[i]->IsZombie())
        {
            cout << "ERROR: could not open " << fileName << endl;
            return;
        }
        events[i] = (TTree*)fp[i]->Get("events");
        if (!events[i])
        {
            cout << "ERROR: no TTree called \"events\" in " << fileName << endl;
            return;
        }
        init(events[i]);


        // create TH1D histogram for the file i
        string histoName = plotName + "_" + to_string(i);
        histo[i] = new TH1D(histoName.c_str(), histoName.c_str(), nBins, xMin, xMax);
        histo[i]->SetDirectory(nullptr); // keep the histogram alive even if the file is closed
        histo[i]->Sumw2();
        histo[i]->SetFillColor(fillColors[i]);
        histo[i]->SetLineColor(lineColors[i]);
        histo[i]->GetXaxis()->SetNdivisions(509);
        histo[i]->GetYaxis()->SetNdivisions(509);
        histo[i]->GetXaxis()->SetTitle(xlabel.c_str());
        histo[i]->GetYaxis()->SetTitle(ylabel.c_str());

        // if i!= 0 add histogram to the MC histogram stack, else treat it as data (i == 0)
        if (i != 0){hs->Add(histo[i]); leg->AddEntry(histo[i], labels[i].c_str(), "f");}
        if (i == 0){histo[i]->SetFillStyle(0); histo[i]->SetFillColor(0);leg->AddEntry(histo[i], labels[i].c_str(), "pe");}

        // see how many entries (unweighted events) the tree has
        Long64_t nEvents = Long64_t(fraction*events[i]->GetEntries());
        cout <<"analyzing " << nEvents << " unweighted events of " << labels[i] << endl;

        // --------- the magic starts here --------- //
        // event loop -- j index
        for(Long64_t j = 0 ; j<nEvents ; ++j)
        {
            events[i]->GetEntry(j);

            // by default the event will be rejected, unless it qualifies the desired selection below
            bool selection = false;
            float var = 0;

            // define selection (analysis cuts) and the variable to be filled in the histogram
            // mumu: the two leading leptons are muons of opposite charge, with Medium ID and tight isolation
            // (kWeight has the scale factors for these), pT > 27 and 20 GeV, the single-muon trigger fired
            // and at least one of the two muons is matched to it
            if(nleps >= 2 && abs(lepID[0]) == 13 && abs(lepID[1]) == 13 && lepID[0]*lepID[1] < 0 &&
               lepMediumID[0] && lepMediumID[1] && lepTightIso[0] && lepTightIso[1] &&
               lepPt[0] > 27 && lepPt[1] > 20 &&
               HLT_mu1 && (lepTriggerMatch[0] || lepTriggerMatch[1]))
            {
                selection = true;
                var       = lepPt[0];
            }

            // apply selection and fill the histogram with the computed variable taking into account the event weight
            if(selection) histo[i]->Fill(var, kWeight);

        }
        // --------- the magic ends here --------- //

       if(i !=0 ) h_mc->Add(histo[i]); // add histo to h_mc if it's not data histo

    } // end of file loop

    // draw and save plot
    can->cd();
    // make the y-axis range fit both data and MC (more room on log scale)
    double yMax = std::max(histo[0]->GetMaximum(), h_mc->GetMaximum());
    histo[0]->SetMaximum(setLogy ? 10*yMax : 1.5*yMax);
    histo[0]->Draw("e1");
    hs->Draw("hist same");
    h_mc->Draw("hist same");
    leg->Draw("same");
    histo[0]->Draw("e1 same");
    histo[0]->Draw("axis same");
    if(setLogy) can->SetLogy();
    string fileName_png = plotName + ".png";
    string fileName_pdf = plotName + ".pdf";
    can->SaveAs(fileName_pdf.c_str());
    can->SaveAs(fileName_png.c_str());


   // print summary statistics for data and the sum of all MCs
   cout << "###########################" <<endl;
   int iData = 0;
   counts[iData] = histo[iData]->IntegralAndError(0, histo[iData]->GetNbinsX()+1, countsError[iData]); // number of weighted events and their error
   printf("%s :  %2.1f ± %2.1f \n", labels[iData].c_str(), counts[iData], countsError[iData]);

   int iMC = nFiles; // last element of counts[] is for all MCs summed
   counts[iMC] = h_mc->IntegralAndError(0, h_mc->GetNbinsX()+1, countsError[iMC]); // number of weighted events and their error
   printf("%s :  %2.1f ± %2.1f \n", "MC  ", counts[iMC], countsError[iMC]);
   if (counts[iMC] != 0) printf("Data/MC = %.3f\n", counts[iData]/counts[iMC]);

   cout << "###########################" <<endl;
   // print out statistics for each MC
   for (int i = 1; i < nFiles; ++i)
   {
        countsError[i]=0;
        counts[i] = histo[i]->IntegralAndError(0, histo[i]->GetNbinsX()+1, countsError[i]); // number of weighted events and their error
        printf("%s :  %2.1f ± %2.1f \n", labels[i].c_str(), counts[i], countsError[i]);
   }

}
































//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////    you can ignore all lines of code below this line        ////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////

// setTDRStyle for the plots
void setTDRStyle()
{
  TStyle *tdrStyle = new TStyle("tdrStyle","Style for P-TDR");

  // For the canvas:
  tdrStyle->SetCanvasBorderMode(0);
  tdrStyle->SetCanvasColor(kWhite);
  tdrStyle->SetCanvasDefH(600); //Height of canvas
  tdrStyle->SetCanvasDefW(600); //Width of canvas
  tdrStyle->SetCanvasDefX(0);   //Position on screen
  tdrStyle->SetCanvasDefY(0);

  // For the Pad:
  tdrStyle->SetPadBorderMode(0);
  tdrStyle->SetPadColor(kWhite);
  tdrStyle->SetPadGridX(false);
  tdrStyle->SetPadGridY(false);
  tdrStyle->SetGridColor(0);
  tdrStyle->SetGridStyle(3);
  tdrStyle->SetGridWidth(1);

  // For the frame:
  tdrStyle->SetFrameBorderMode(0);
  tdrStyle->SetFrameBorderSize(1);
  tdrStyle->SetFrameFillColor(0);
  tdrStyle->SetFrameFillStyle(0);
  tdrStyle->SetFrameLineColor(1);
  tdrStyle->SetFrameLineStyle(1);
  tdrStyle->SetFrameLineWidth(1);

  tdrStyle->SetHistLineColor(1);
  tdrStyle->SetHistLineStyle(0);
  tdrStyle->SetHistLineWidth(1);

  tdrStyle->SetEndErrorSize(2);
  tdrStyle->SetErrorX(0.);

  tdrStyle->SetMarkerStyle(20);
  tdrStyle->SetMarkerSize(1.2);

  //For the fit/function:
  tdrStyle->SetOptFit(1);
  tdrStyle->SetFitFormat("5.4g");
  tdrStyle->SetFuncColor(2);
  tdrStyle->SetFuncStyle(1);
  tdrStyle->SetFuncWidth(1);

  //For the date:
  tdrStyle->SetOptDate(0);

  // For the statistics box:
  tdrStyle->SetOptFile(0);
  tdrStyle->SetOptStat(0); // To display the mean and RMS:   SetOptStat("mr");
  tdrStyle->SetStatColor(kWhite);
  tdrStyle->SetStatFont(42);
  tdrStyle->SetStatFontSize(0.025);
  tdrStyle->SetStatTextColor(1);
  tdrStyle->SetStatFormat("6.4g");
  tdrStyle->SetStatBorderSize(1);
  tdrStyle->SetStatH(0.1);
  tdrStyle->SetStatW(0.15);

  // Margins:
  tdrStyle->SetPadTopMargin(0.05);
  tdrStyle->SetPadBottomMargin(0.13);
  tdrStyle->SetPadLeftMargin(0.13);
  tdrStyle->SetPadRightMargin(0.05);

  // For the Global title:

  //  tdrStyle->SetOptTitle(0);
  tdrStyle->SetTitleFont(42);
  tdrStyle->SetTitleColor(1);
  tdrStyle->SetTitleTextColor(1);
  tdrStyle->SetTitleFillColor(10);
  tdrStyle->SetTitleFontSize(0.05);

  // For the axis titles:

  tdrStyle->SetTitleColor(1, "XYZ");
  tdrStyle->SetTitleFont(42, "XYZ");
  tdrStyle->SetTitleSize(0.06, "XYZ");
  tdrStyle->SetTitleXOffset(0.9);
  tdrStyle->SetTitleYOffset(1.05);

  // For the axis labels:

  tdrStyle->SetLabelColor(1, "XYZ");
  tdrStyle->SetLabelFont(42, "XYZ");
  tdrStyle->SetLabelOffset(0.007, "XYZ");
  tdrStyle->SetLabelSize(0.05, "XYZ");

  // For the axis:

  tdrStyle->SetAxisColor(1, "XYZ");
  tdrStyle->SetStripDecimals(kTRUE);
  tdrStyle->SetTickLength(0.03, "XYZ");
  tdrStyle->SetNdivisions(510, "XYZ");
  tdrStyle->SetPadTickX(1);  // To get tick marks on the opposite side of the frame
  tdrStyle->SetPadTickY(1);

  // Change for log plots:
  tdrStyle->SetOptLogx(0);
  tdrStyle->SetOptLogy(0);
  tdrStyle->SetOptLogz(0);

  tdrStyle->cd();

  // --- set nice colors in 2D

  const Int_t NRGBs = 5;
  const Int_t NCont = 255;

  Double_t stops[NRGBs] = { 0.00, 0.34, 0.61, 0.84, 1.00 };
  Double_t red[NRGBs]   = { 0.00, 0.00, 0.87, 1.00, 0.51 };
  Double_t green[NRGBs] = { 0.00, 0.81, 1.00, 0.20, 0.00 };
  Double_t blue[NRGBs]  = { 0.51, 1.00, 0.12, 0.00, 0.00 };
  TColor::CreateGradientColorTable(NRGBs, stops, red, green, blue, NCont);
  gStyle->SetNumberContours(NCont);

  // --- set default Sumw2
  TH1::SetDefaultSumw2(true);
}

void init(TTree *events)
{
   // Set branch addresses
   events->SetBranchAddress("runNum",&runNum);
   events->SetBranchAddress("randRunNum",&randRunNum);
   events->SetBranchAddress("eventNum",&eventNum);
   events->SetBranchAddress("isData",&isData);
   events->SetBranchAddress("dsid",&dsid);
   events->SetBranchAddress("l1l2M",&l1l2M);
   events->SetBranchAddress("l1l2Pt",&l1l2Pt);
   events->SetBranchAddress("l1l2Eta",&l1l2Eta);
   events->SetBranchAddress("l1l2Phi",&l1l2Phi);
   events->SetBranchAddress("l1l2DPhi",&l1l2DPhi);
   events->SetBranchAddress("l1l2DR",&l1l2DR);
   events->SetBranchAddress("nleps",&nleps);
   events->SetBranchAddress("lepPt",lepPt);
   events->SetBranchAddress("lepEta",lepEta);
   events->SetBranchAddress("lepPhi",lepPhi);
   events->SetBranchAddress("lepM",lepM);
   events->SetBranchAddress("lepID",lepID);
   events->SetBranchAddress("lepIso",lepIso);
   events->SetBranchAddress("lepCaloIso",lepCaloIso);
   events->SetBranchAddress("lepLooseID",lepLooseID);
   events->SetBranchAddress("lepMediumID",lepMediumID);
   events->SetBranchAddress("lepTightID",lepTightID);
   events->SetBranchAddress("lepLooseIso",lepLooseIso);
   events->SetBranchAddress("lepTightIso",lepTightIso);
   events->SetBranchAddress("lepD0Sig",lepD0Sig);
   events->SetBranchAddress("lepZ0SinTheta",lepZ0SinTheta);
   events->SetBranchAddress("lepTTVA",lepTTVA);
   events->SetBranchAddress("lepTriggerMatch",lepTriggerMatch);
   events->SetBranchAddress("njets",&njets);
   events->SetBranchAddress("jetPt",jetPt);
   events->SetBranchAddress("jetEta",jetEta);
   events->SetBranchAddress("jetPhi",jetPhi);
   events->SetBranchAddress("jetM",jetM);
   events->SetBranchAddress("jetBTag",jetBTag);
   events->SetBranchAddress("jetJVT",jetJVT);
   events->SetBranchAddress("jetFJVT",jetFJVT);
   events->SetBranchAddress("corMET",&corMET);
   events->SetBranchAddress("corMETPhi",&corMETPhi);
   events->SetBranchAddress("corMETSig",&corMETSig);
   events->SetBranchAddress("HLT_e1",&HLT_e1);
   events->SetBranchAddress("HLT_mu1",&HLT_mu1);
   events->SetBranchAddress("HLT_e1e2",&HLT_e1e2);
   events->SetBranchAddress("HLT_mu1mu2",&HLT_mu1mu2);
   events->SetBranchAddress("HLT_met",&HLT_met);
   events->SetBranchAddress("HLTmatch_e1",&HLTmatch_e1);
   events->SetBranchAddress("HLTmatch_mu1",&HLTmatch_mu1);
   events->SetBranchAddress("HLTmatch_e1e2",&HLTmatch_e1e2);
   events->SetBranchAddress("HLTmatch_mu1mu2",&HLTmatch_mu1mu2);
   events->SetBranchAddress("HLTmatch_lep",&HLTmatch_lep);
   events->SetBranchAddress("HLTmatch_dilep",&HLTmatch_dilep);
   events->SetBranchAddress("kWeight",&kWeight);
   events->SetBranchAddress("mcWeight",&mcWeight);
   events->SetBranchAddress("lumiWeight",&lumiWeight);
   events->SetBranchAddress("sfPU",&sfPU);
   events->SetBranchAddress("sfElectron",&sfElectron);
   events->SetBranchAddress("sfMuon",&sfMuon);
   events->SetBranchAddress("sfTrigLep",&sfTrigLep);
   events->SetBranchAddress("sfTrigMu",&sfTrigMu);
   events->SetBranchAddress("sfTrigEl",&sfTrigEl);
   events->SetBranchAddress("sfTrigDiMu",&sfTrigDiMu);
   events->SetBranchAddress("sfTrigDiEl",&sfTrigDiEl);
   events->SetBranchAddress("sfTrigMultiLep",&sfTrigMultiLep);
   events->SetBranchAddress("sfBTag",&sfBTag);
   events->SetBranchAddress("sfJVT",&sfJVT);
   events->SetBranchAddress("sfFJVT",&sfFJVT);

   // read only the branches in usedBranches (faster), unless readAllBranches = true
   if (!readAllBranches)
   {
       events->SetBranchStatus("*", 0);
       for (const string &name : usedBranches) events->SetBranchStatus(name.c_str(), 1);
   }
}

// main() is used only when compiling with g++ (root makePlot.C and root makePlot.C++ call makePlot() directly)
#if !defined(__CLING__) && !defined(__ACLIC__)
int main(){makePlot(); return 0;}
#endif
