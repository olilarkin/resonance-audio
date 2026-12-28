#!/usr/bin/env python3
"""Packs a profile's filters into a file for SetBinauralProfileFilters().

Usage: pack_obr_filters.py ambient|reverberant <output file>
The file has the samples of the generated C++ arrays, in their order (orders 1
to 3, left ear before right), as 16-bit little-endian integers.
"""

import array
import os
import re
import sys


def main(profile, output):
    source = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                          'generated', 'obr_filters_%s.cc' % profile)
    with open(source) as f:
        arrays = re.findall(r'k%s(\d)([LR])\[(\d+)\] = \{([^}]*)\}' %
                            profile.capitalize(), f.read())
    assert [order + ear for order, ear, _, _ in arrays] == [
        '1L', '1R', '2L', '2R', '3L', '3R']
    data = array.array('h')
    for _, _, size, text in arrays:
        values = [int(value) for value in text.split(',') if value.strip()]
        assert len(values) == int(size)
        data.extend(values)
    if sys.byteorder == 'big':
        data.byteswap()
    with open(output, 'wb') as f:
        data.tofile(f)


if __name__ == '__main__':
    if len(sys.argv) != 3 or sys.argv[1] not in ('ambient', 'reverberant'):
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
