
Dual ISO
========

:Author: a1ex
:License: GPL
:Summary: Dynamic range improvement by using two ISOs in one picture
:Forum: https://www.magiclantern.fm/forum/index.php?topic=7139.0

On the EOS 7D, use full-size RAW stills only. Each pair of rows
alternates between two ISO gains. Convert the CR2 with cr2hdr
to recover shadows. Fine detail may show aliasing or moire.

Quick start
-----------

* Set M mode, full RAW only and ISO 100. Protect highlights.
* In Expo, enable Dual ISO and press Q. Try Recovery ISO 400.
* Check Photo status. The EV gap is not the gain in dynamic range.
* Take one shot. Turn Dual ISO off for a comparison shot.

RAW+JPG
-------

* Protect JPG is on by default. Both files use normal ISO.
* D-OFF JPG means Dual ISO is paused. D WAIT means wait.
* With protection off, DUAL JPG! warns of stripes in the JPG.
* DUAL +1.6 is estimated DR gain. Check ISOs on the bottom bar.

Processing
----------

* Keep the original CR2. Stripes in a 7D preview are expected.
* Convert the Dual ISO shot to DNG before lifting shadows.
* Check fine detail at 100%. Try a smaller ISO gap if needed.
* Leave alternating shots and custom prefixes off for bursts.
