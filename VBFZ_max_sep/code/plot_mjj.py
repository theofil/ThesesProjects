import h5py
import numpy as np
import requests
import matplotlib.pyplot as plt


class RemoteH5File:
    """Seekable, read-only file-like wrapper around an HTTP(S) URL.

    Passed directly to h5py.File(), this lets h5py do random-access reads
    into a remote HDF5 file via byte-range GET requests, so only the small
    fraction of bytes actually needed (mostly HDF5 metadata plus the
    requested datasets) is transferred — the file is never saved to disk.
    Requires the server to support range requests (Accept-Ranges: bytes).
    """

    def __init__(self, url, session=None):
        self.url = url
        self.session = session or requests.Session()
        self.pos = 0
        head = self.session.head(url, allow_redirects=True)
        head.raise_for_status()
        self.size = int(head.headers["Content-Length"])

    def seek(self, offset, whence=0):
        if whence == 0:
            self.pos = offset
        elif whence == 1:
            self.pos += offset
        elif whence == 2:
            self.pos = self.size + offset
        return self.pos

    def tell(self):
        return self.pos

    def read(self, size=-1):
        end = self.size - 1 if size is None or size < 0 else min(self.pos + size, self.size) - 1
        if self.pos > end:
            return b""
        r = self.session.get(self.url, headers={"Range": f"bytes={self.pos}-{end}"})
        r.raise_for_status()
        data = r.content
        self.pos += len(data)
        return data

    def readable(self):
        return True

    def writable(self):
        return False

    def seekable(self):
        return True


# For repeated/heavier use it's better to download these files locally and point h5py.File()
# straight at the local path, instead of RemoteH5File — one download instead of re-fetching
# ranges over the network on every run.
sig = h5py.File(RemoteH5File("https://theofil.web.cern.ch/files/christos/VBFZ_herwig.h5"), "r")
bkg = h5py.File(RemoteH5File("https://theofil.web.cern.ch/files/christos/QCDZjj_herwig.h5"), "r")

L = 1  # integrated luminosity, in pb^-1

mjj_sig, w_sig = sig["mjj"][:], sig["kWeight"][:] * L
mjj_bkg, w_bkg = bkg["mjj"][:], bkg["kWeight"][:] * L

bins = np.linspace(0, 3000, 61)
plt.hist(mjj_sig, bins=bins, weights=w_sig, histtype="step", label="VBF Z")
plt.hist(mjj_bkg, bins=bins, weights=w_bkg, histtype="step", label="QCD Z")
plt.xlabel(r"$m_{jj}$ [GeV]")
plt.ylabel(r"expected events / bin, for $L = 1\ \mathrm{pb}^{-1}$")
plt.yscale("log")
plt.legend()
plt.savefig("mjj_signal_vs_background.png")

# Close explicitly: with a custom file-like object, letting h5py's cleanup run
# at interpreter shutdown instead can segfault on some h5py/HDF5 builds.
sig.close()
bkg.close()
