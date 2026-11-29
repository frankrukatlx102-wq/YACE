# Third-Party Notices

## Maelstrom NNUE weights and magic constants

`yace.nnue` is derived from `engine/nn_weights/512.bin` in Maelstrom v3.3.0 by
Saigautam Bonam.

Source: https://github.com/saisree27/Maelstrom

The original file is 789,568 bytes. YACE stores the first 789,506 bytes, which
exactly contain the trained `(768 -> 512) x 2 -> 1` SCReLU network fields; the
removed 62 trailing bytes are alignment padding. No trained weights were
changed.

The rook and bishop magic multipliers in `bitboard.cpp` are the constants used
by Maelstrom v3.3.0, which in turn credits the Chess Programming video series.
Maelstrom is distributed under the MIT License:

```text
MIT License

Copyright (c) 2022 Saigautam Bonam

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

Maelstrom reports that its network was trained using Leela Chess Zero and
Stockfish-derived data. Leela Chess Zero training data is distributed under
the Open Database License 1.0. Attribution: the Leela Chess Zero project,
https://lczero.org/. See https://storage.lczero.org/files/training_data/LICENSE.txt.

## Patricia

The partially asymmetrical evaluation, sacrifice compensation, draw contempt,
root-side attack scaling, and complexity ideas are informed by Patricia by Adam
Kulju (MIT License):

Source: https://github.com/Adam-Kulju/Patricia

Patricia source code and Patricia network weights are not included in YACE.

## incbin concept

`incbin.h` is a compact comment-free implementation of the well-known incbin
translation-unit inclusion technique. It emits a `.rodata` section label, an
`.incbin` directive, and data end/size symbols. It contains no third-party
source text beyond the generic macro technique.
