#!/usr/bin/env python3
"""Front panel positions for plugin/Layout.h, from a straight front photo of a unit (3000 x 1800; a third-party picture, not in the repository).

Every number in P is a pixel position read off that photo (gridded crops at full resolution).
The photo looks at the sloping face from the front: rows higher up are narrower (the column pitch is
126.9 px in the channel A knob row at y 524 and 132.14 px in the jack row at y 1047) and the face is
foreshortened (tick circles and jack holes are 0.84 to 0.91 as high as wide; 0.88 is used).
The lower face is vertical and seen square on.  Output: editor units, 1240 across the panel.
"""
import math

W = 1240.0
U = W / (2704.0 - 296.0)          # units per pixel in the jack row (panel edges at x 296 and 2704)
FORESHORTEN = 0.88
TOP, FOLD, BOTTOM = 350.0, 1135.0, 1492.0
BAR = 40.0

def s(y): return (121.65 + 0.01002 * y) / 132.14
def Y(y):
    if y <= FOLD: return BAR + U / FORESHORTEN * 132.14 / 0.01002 * math.log((121.65 + 0.01002 * y) / (121.65 + 0.01002 * TOP))
    return Y(FOLD) + (y - FOLD) * U
def X(x, y): return W / 2 + (x - 1500.0) / (s(y) if y <= FOLD else 1.005) * U
def R(r, y): return r / (s(y) if y <= FOLD else 1.0) * U

P = {
    # knobs: centre of the tick circle
    'clock': (772.8, 478.7), 'mode': (765.4, 665.0), 'portA': (426.9, 829.9), 'portB': (623.0, 830.7), 'duty': (819.4, 832.0),
    'a1': (1151.0, 524.0), 'a12': (2547.0, 524.0), 'b1': (1150.6, 693.0), 'b12': (2561.0, 693.0), 'c1': (1145.3, 866.7),
    'num1': (1157.8, 384.0), 'num12': (2533.0, 384.0), 'led1': (1160.0, 419.0), 'led12': (2536.6, 419.0),
    'ends': (1151.0 - 31.0, 570.7), 'endsR': (1151.0 + 35.0, 570.7),
    # keys
    'ssKey': (522.5, 473.0), 'stepKey': (505.5, 664.0), 'ssText': (521.6, 411.0), 'ssArrow': (521.6, 423.0),
    'stepText': (510.0, 602.0), 'stepArrow': (510.0, 616.0),
    # clock and mode lettering
    'vc1': (778.6, 388.0), 'vc2': (778.6, 400.7), 'slow': (715.0, 545.0), 'fast': (823.0, 547.0), 'clockLed': (896.5, 480.0),
    'seqMode': (766.4, 564.0), 'gA': (666.0, 647.0), 'gB': (682.0, 618.0), 'gC': (723.0, 594.4), 'gD': (801.0, 595.0), 'gE': (844.0, 619.0), 'gF': (856.0, 647.0),
    'portAText': (432.7, 759.2), 'portBText': (627.9, 760.0), 'dutyText': (822.6, 761.0),
    'portA0': (388.0, 879.0), 'portA10': (454.5, 880.0), 'portB0': (586.0, 880.5), 'portB10': (651.9, 881.0), 'dutyL': (778.6, 882.0), 'dutyR': (854.8, 882.0),
    # channel blocks
    'chA': (1020.7, 470.0), 'chA2': (1020.7, 488.0), 'ledA': (1022.6, 511.4), 'swA': (1021.5, 555.0), 'swA1': (983.8, 586.0), 'swA5': (1046.4, 586.0), 'screwA': (1017.9, 598.0),
    'chB': (1015.0, 640.0), 'chB2': (1015.0, 657.0), 'ledB': (1016.0, 681.0), 'swB': (1015.0, 725.0), 'swB1': (977.0, 757.0), 'swB5': (1040.0, 757.0), 'screwB': (1011.0, 768.0),
    'chC': (1006.0, 856.0), 'chC2': (1006.0, 874.0),
    # lines
    'vTop': (944.0, 360.0), 'vBottom': (929.0, 950.0), 'hLeft': (339.0, 742.0), 'hRight': (924.0, 742.0), 'foldLine': (1500.0, 1120.0),
    # jack row
    'jA': (403.6, 1047.0), 'jReset': (940.5, 1047.0), 't1': (1146.0, 1047.0), 't12': (2599.5, 1047.0),
    'jackText1': (403.6, 982.0), 'jackText2': (403.6, 995.0), 'jackRange': (403.6, 1094.5), 'trigOutText': (1059.0, 995.0), 'trigOutRange': (1067.0, 1094.0),
    # screws
    's1': (377.5, 431.0), 's2': (437.8, 475.5), 's3': (421.9, 665.4), 's4': (2619.0, 431.0), 's5': (320.7, 1041.7), 's6': (2679.5, 1042.5),
    # lower face
    'extText': (372.0, 1178.0), 'lowLabel': (397.5, 1231.0), 'lowRange1': (397.5, 1344.0), 'lowRange2': (397.5, 1360.0),
    'jStep': (397.5, 1286.0), 'jSS': (531.5, 1286.0), 'jLin': (664.5, 1286.0), 'jX2': (797.5, 1286.0), 'jDiv2': (935.5, 1286.0),
    'jIn1': (1138.0, 1286.0), 'jIn2': (1268.0, 1286.0), 'jOut': (1404.0, 1286.0), 'plus': (1203.0, 1287.0), 'equals': (1335.0, 1287.0),
    'bracketL': (664.7, 1230.0), 'bracketR': (933.0, 1230.0), 'line1': (1025.0, 1157.0), 'line1b': (1025.0, 1456.0), 'line2': (1492.0, 1157.0),
    'mixText': (1096.0, 1178.0), 'logo': (1558.0, 1234.0), 'logoBR': (1749.0, 1297.0), 'sub': (1558.0, 1310.0), 'subBR': (1974.0, 1345.0),
    's7': (414.0, 1451.0), 's8': (1138.0, 1448.0), 's9': (1854.0, 1448.0), 's10': (2580.0, 1454.0),
    'bottom': (1500.0, BOTTOM), 'fold': (1500.0, FOLD),
}
RADII = {'stepTick': (50.7, 524.0), 'stepSkirt': (41.9, 866.7), 'portTick': (56.4, 830.0), 'clockTick': (69.0, 478.7), 'clockSkirt': (57.8, 478.7),
         'modeSkirt': (62.5, 665.0), 'jackNut': (33.0, 1047.0), 'keyHalfW': (45.5, 473.0), 'keyHalfH': (42.0 / FORESHORTEN, 473.0),
         'switchHalfW': (34.5, 555.0), 'switchHalfH': (15.0 / FORESHORTEN, 555.0)}

if __name__ == '__main__':
    for k, (x, y) in P.items(): print(f'{k:12s} {X(x, y):7.1f} {Y(y):7.1f}')
    for k, (r, y) in RADII.items(): print(f'{k:12s} r {R(r, y):5.1f}')
