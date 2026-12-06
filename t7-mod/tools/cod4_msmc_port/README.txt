COD4 BO2 MSMC converter
From the T7MP-MOD source folder on Windows, run

  py -m pip install numpy scipy Pillow
  py tools/prepared_msmc_port/port.py
  py tools/cod4_msmc_port/port_cod4_msmc.py

The first command script prepares the supplied animation inputs. The second
uses the bundled COD4-Source files and writes the finished model, motion,
audio and GSC under tools/cod4_msmc_port/output/.t7mp-mod.
For this release the game-ready assets are already in the update ZIP.

The v25 asset reader follows mauserzjeh/cod-asset-importer (GPL-3.0).
https://github.com/mauserzjeh/cod-asset-importer
The license is included alongside this file.
