"""The four youth memories, expressed in the roomWJY4 interior frame.

Each prop is (asset path or import alias, x, y, base z, plan size, yaw).
XY runs from 0 to 1 over the usable 16.9 m square. Z is measured from the
finished floor in centimeters. Plan size is the longest local XY dimension.
The four vignettes reserve both central crossing bands for circulation.
"""

_WJY = '/Game/WJYcomponent/roomWJY1components'
_JGI = '/Game/WJYcomponent/JGI54551755636_fbx'
_WEST = '/Game/WJYcomponent/OldWestV614097b70135V2/data/Content/OldWest/VOL5/Meshes'
_FJH = '/Game/FJHcomponent/Props'


def _ph(name):
    return f'{_WJY}/PolyHaven/{name}/Meshes/SM_PH_{name}'


def _old(name):
    return f'{_WJY}/Meshes/SM_WJY_{name}'


def _fbx(name):
    return f'{_JGI}/{name}'


def _western(name):
    return f'{_WEST}/SM_{name}'


def _prop(group, folder, mesh):
    return f'{_FJH}/{group}/{folder}/StaticMeshes/{mesh}'


_CONSOLE = _ph('chinese_console_table')
_TEA_TABLE = _ph('chinese_tea_table')
_STOOL = _ph('chinese_stool')
_BASKET = _ph('wicker_basket_01')
_DESK = _fbx('c1fbbc1f-c011-4a14-b6ee-0049230edef7')
_NARROW_DESK = _fbx('2c4472d2-27e6-4b12-bdb7-36c1aa6f2ae6')
_CHAIR = _fbx('563cce2c-78f8-4db6-848b-e7fa033153dc')
_FRAME = _old('PhotoFrame')
_PAPER = _old('PaperSheet')
_BOOK = _old('SchoolBook')

# Model bounds determine support heights after XY scaling; e.g. the console is
# 171.96 cm long and 66.07 cm tall. A 0.5 cm lift clears the modeled tabletop.
def _deck(size, native_plan, native_height):
    return round(size * native_height / native_plan + 0.5, 2)


def _console_top(size):
    return _deck(size, 171.96, 66.07)


def _tea_top(size):
    return _deck(size, 84.13, 49.86)


_STUDY_DESK_TOP = _deck(158, 138.05, 84.14)
_LETTER_DESK_TOP = _deck(146, 124.19, 82.07)


ROOMS = {
    5: {
        'title': '六十年代 · 窗边读书',
        'palette': ((0.46, 0.375, 0.245), (0.170, 0.102, 0.057), (0.092, 0.194, 0.118)),
        'props': [
            # Study desk and slanted chair under the window; supplies stay on the desk.
            (_DESK, .297, .740, 0, 158, 86),
            (_CHAIR, .302, .676, 0, 52, 8),
            (_BOOK, .274, .738, _STUDY_DESK_TOP, 28, -12),
            (_old('Abacus'), .319, .746, _STUDY_DESK_TOP, 35, 9),
            (_PAPER, .278, .723, _STUDY_DESK_TOP, 16, -19),
            (_old('OilLamp'), .333, .733, _STUDY_DESK_TOP, 18, -11),
            # A second writing corner with paper and a book left open to return to.
            (_NARROW_DESK, .241, .253, 0, 146, 91),
            (_CHAIR, .244, .326, 0, 50, 172),
            (_BOOK, .226, .250, _LETTER_DESK_TOP, 26, 16),
            (_old('PaperSheet'), .261, .251, _LETTER_DESK_TOP, 24, -12),
            (_BASKET, .150, .270, 0, 49, 18),
            # Across the room: book storage and an old family photograph.
            (_ph('chinese_cabinet'), .866, .805, 0, 102, 180),
            (_CONSOLE, .717, .756, 0, 138, 177),
            (_FRAME, .703, .756, _console_top(138), 18, 175),
            (_BOOK, .738, .756, _console_top(138), 24, 4),
            (_STOOL, .741, .273, 0, 47, 18),
            (_old('ClothShoes'), .779, .251, 0, 34, 26),
        ],
    },
    6: {
        'title': '七十年代 · 搪瓷饭桌',
        'palette': ((0.324, 0.438, 0.360), (0.281, 0.256, 0.202), (0.426, 0.144, 0.086)),
        'props': [
            # Coal and hot water along the back work surface; food opposite.
            ('@coal_stove', .178, .699, 0, 90, 12),
            (_CONSOLE, .259, .805, 0, 154, 0),
            ('@modified_thermos', .227, .804, _console_top(154), 19, -14),
            (_old('EnamelMug'), .263, .810, _console_top(154), 12, 17),
            (_old('ClayJar'), .333, .803, 0, 45, 17),
            (_old('Firewood'), .132, .755, 0, 53, -28),
            (_TEA_TABLE, .714, .268, 0, 128, 4),
            (_STOOL, .639, .267, 0, 45, -13),
            (_STOOL, .787, .284, 0, 45, 21),
            ('@pot_enamel_01', .725, .252, _tea_top(128), 33, -8),
            (_prop('rice_bowl', 'rice_bowl', 'rice_bowl'), .690, .268, _tea_top(128), 17, 2),
            (_prop('plate_greens', 'plate_greens', 'plate_greens'), .722, .286, _tea_top(128), 25, -9),
            (_prop('chopsticks', 'chopsticks', 'chopsticks'), .683, .285, _tea_top(128), 23, -17),
            # Storage by the far wall, a separate washing corner near the door.
            (_ph('chinese_cabinet'), .844, .768, 0, 108, 180),
            (_BASKET, .748, .783, 0, 53, 22),
            (_old('RiceJar'), .691, .726, 0, 49, -5),
            (_old('EnamelBasin'), .242, .276, 0, 54, 9),
            (_old('WashBoard'), .281, .229, 0, 37, -25),
        ],
    },
    7: {
        'title': '七十年代末 · 缝纫与远行',
        'palette': ((0.412, 0.326, 0.346), (0.223, 0.129, 0.088), (0.311, 0.115, 0.158)),
        'props': [
            # The treadle machine and sewing basket are a single working area.
            ('@sewing_table', .272, .746, 0, 125, 2),
            (_CHAIR, .281, .668, 0, 51, 175),
            (_BASKET, .178, .735, 0, 51, -21),
            (_old('Quilt'), .187, .805, 0, 62, 17),
            # Bed and low table with a clock. The folded clothes and shoes sit on the floor.
            ('@vintage_day_bed', .774, .769, 0, 206, -5),
            (_TEA_TABLE, .662, .730, 0, 66, -3),
            ('@alarm_clock_01', .662, .732, _tea_top(66), 18, -8),
            (_old('ClothShoes'), .771, .665, 0, 34, 19),
            (_old('Quilt'), .869, .687, 0, 57, -14),
            # A packed chest and keepsakes are placed apart from the bed.
            (_old('Trunk'), .733, .255, 0, 103, -14),
            (_ph('chinese_cabinet'), .845, .273, 0, 103, 180),
            (_STOOL, .690, .330, 0, 46, 31),
            (_CONSOLE, .257, .248, 0, 152, 0),
            (_FRAME, .227, .248, _console_top(152), 20, 11),
            (_PAPER, .261, .249, _console_top(152), 16, -19),
            (_old('PaperSheet'), .282, .247, _console_top(152), 22, 17),
            (_old('ClayJar'), .150, .304, 0, 42, 23),
        ],
    },
    8: {
        'title': '八十年代 · 电视与磁带',
        'palette': ((0.296, 0.392, 0.445), (0.278, 0.172, 0.088), (0.525, 0.241, 0.071)),
        'props': [
            # CRT against the far side, with a worn mat and seats facing it.
            (_TEA_TABLE, .759, .797, 0, 107, 3),
            ('@Television_01', .759, .797, _tea_top(107), 57, 180),
            (_western('Rugs_02b'), .752, .699, 0, 212, -12),
            (_western('Armchair_01a'), .720, .647, 1.0, 88, -6),
            (_western('Bench_01a'), .858, .737, 0, 125, 91),
            # A separate listening surface with the cassette, listening notes and fan.
            (_CONSOLE, .284, .761, 0, 154, 0),
            ('@portable_cassette_player', .280, .760, _console_top(154), 24, -8),
            (_BOOK, .302, .764, _console_top(154), 17, 22),
            (_PAPER, .318, .762, _console_top(154), 14, -15),
            (_prop('desk_fan', 'desk_fan', 'desk_fan'), .249, .759, _console_top(154), 27, 27),
            # A low tea table and the family photo give the screen room a lived-in scale.
            (_TEA_TABLE, .235, .256, 0, 110, -9),
            ('@tea_set_01', .235, .255, _tea_top(110), 56, 8),
            (_STOOL, .143, .253, 0, 46, -18),
            (_STOOL, .324, .278, 0, 46, 19),
            (_CONSOLE, .751, .272, 0, 144, 179),
            (_FRAME, .720, .271, _console_top(144), 18, 172),
            (_prop('antique_ceramic_vase_01', 'antique_ceramic_vase_01_1k', 'antique_ceramic_vase_01_1k'), .779, .272, _console_top(144), 21, -8),
        ],
    },
}


# Small secondary scenes fill the quieter sides without entering the cross.
ROOMS[5]['props'] += [
    (_ph('chinese_armchair'), .704,.189,0,94,12),
    (_TEA_TABLE, .761,.176,0,82,0),
    (_BOOK, .756,.173,_tea_top(82),25,10),
    (_old('EnamelMug'), .773,.180,_tea_top(82),12,18),
    (_ph('chinese_cabinet'), .133,.690,0,108,90),
    (_old('Trunk'), .168,.641,0,93,8),
]
ROOMS[6]['props'] += [
    (_ph('chinese_cabinet'), .135,.335,0,113,90),
    (_CONSOLE, .245,.188,0,143,0),
    (_old('EnamelBasin'), .217,.188,_console_top(143),43,4),
    (_old('EnamelMug'), .264,.187,_console_top(143),12,12),
    (_STOOL, .303,.208,0,48,12),
    (_old('RiceSack'), .788,.175,0,52,-13),
]
ROOMS[7]['props'] += [
    (_old('OpenShelf'), .188,.161,0,117,0),
    (_STOOL, .259,.326,0,48,18),
    (_old('Trunk'), .344,.823,0,82,4),
    (_old('EnamelBasin'), .884,.823,0,53,10),
    (_old('EnamelMug'), .659,.717,_tea_top(66),12,10),
]
ROOMS[8]['props'] += [
    (_ph('chinese_cabinet'), .149,.837,0,106,90),
    (_western('Armchair_01a'), .307,.673,0,83,178),
    (_STOOL, .196,.730,0,47,8),
    (_western('Bench_01a'), .883,.319,0,122,-90),
    (_BASKET, .156,.323,0,47,15),
    (_old('EnamelMug'), .257,.263,_tea_top(110),12,12),
]

