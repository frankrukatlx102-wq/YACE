# Third-Party Notices

## Leorik NNUE weights

`yace.nnue` is the original `640HL-S-5io8-6116M-FRCv1.nnue` from Leorik 3.2 by Thomas Jahn (lithander).
The feature mapping, king buckets and output scaling follow the Leorik 3.2 evaluation code.

Source: https://github.com/lithander/Leorik/tree/3.2/Leorik.Core

The file is 4,937,024 bytes with SHA-256
`8D1DDFF989E0172E9A7B02B745C5BF7E276963F7430C805D19E9E612109284BE`.
The first 4,936,976 bytes contain the trained weights and biases. The remaining bytes are padding.

Leorik is distributed under the MIT License:

```text
MIT License

Copyright (c) 2023 Thomas Jahn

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

## Maelstrom magic constants

The rook and bishop magic multipliers in `bitboard.cpp` are the constants used
by Maelstrom v3.3.0 by Saigautam Bonam, which in turn credits the Chess
Programming video series.

Source: https://github.com/saisree27/Maelstrom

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
