"""Refined youth rooms in the roomWJY4 shell (all measurements are in cm).

Props contain (asset or import alias, normalized X, normalized Y, bottom
above the finished floor, longest local XY side, yaw degrees). Coordinates
map to the 1690 cm usable square of the original 1920 cm room. Each room
keeps the two central access bands from normalized .423 to .577 clear.
"""

_WJY = '/Game/WJYcomponent/roomWJY1components/PolyHaven'
_FJH = '/Game/FJHcomponent/Props'
_JGI = '/Game/WJYcomponent/JGI54551755636_fbx'
_WEST = '/Game/WJYcomponent/OldWestV614097b70135V2/data/Content/OldWest/VOL5/Meshes'


def _ph(name):
    return f'{_WJY}/{name}/Meshes/SM_PH_{name}'


def _fj(group, folder, mesh):
    return f'{_FJH}/{group}/{folder}/StaticMeshes/{mesh}'


def _book(number):
    name = 'book_encyclopedia_set_01'
    return f'{_WJY}/{name}/Meshes/SM_PH_{name}_{name}_book{number:02}'


def _top(size, original_plan, original_height):
    return round(size * original_height / original_plan + .5, 2)


def _console_top(size):
    return _top(size, 171.96, 66.07)


def _tea_top(size):
    return _top(size, 84.13, 49.86)


def _desk_top(size):
    return _top(size, 138.05, 84.14)


def _narrow_top(size):
    return _top(size, 124.19, 82.07)


_CONSOLE = _ph('chinese_console_table')
_TEA = _ph('chinese_tea_table')
_STOOL = _ph('chinese_stool')
_ARMCHAIR = _ph('chinese_armchair')
_BASKET = _ph('wicker_basket_01')
_BUCKET = _ph('wooden_bucket_01')
_POT = _ph('ceramic_pot')
_LANTERN = _ph('Lantern_01')
_DESK = f'{_JGI}/c1fbbc1f-c011-4a14-b6ee-0049230edef7'
_NARROW = f'{_JGI}/2c4472d2-27e6-4b12-bdb7-36c1aa6f2ae6'
_DESK_CHAIR = f'{_JGI}/563cce2c-78f8-4db6-848b-e7fa033153dc'
_MUG = f'{_JGI}/343b3260-1ed4-4994-a272-d4609a27036e'
_BASIN = f'{_JGI}/965f375d-f59a-438f-a6c1-2ad9f180b5aa'
_CHEST = f'{_WEST}/SM_Chest_05c'
_BENCH = f'{_WEST}/SM_Bench_01a'
_RUG = f'{_WEST}/SM_Rugs_02b'
_CRATE = f'{_WEST}/SM_Crate_02a'
_PHOTO = _fj('old_photo', 'old_photo', 'old_photo')
_OPEN_BOOK = _fj('storybooks', 'story_open_boat', 'story_open_boat')
_BOWL = _fj('rice_bowl', 'rice_bowl', 'rice_bowl')
_GREENS = _fj('plate_greens', 'plate_greens', 'plate_greens')
_EGG = _fj('plate_egg', 'plate_egg', 'plate_egg')
_CHOPSTICKS = _fj('chopsticks', 'chopsticks', 'chopsticks')
_BOARD = _fj('kitchen', 'cutting-board', 'cutting-board')
_CUSHION = _fj('floor_cushion', 'floor_cushion', 'floor_cushion')
_FAN = _fj('desk_fan', 'desk_fan', 'desk_fan')
_STOVE = _fj('barrel_stove', 'barrel_stove_1k', 'barrel_stove_1k')

_FRAME = '@standing_picture_frame_01'
_CHAIR = '@painted_wooden_chair_02'
_SOFA = '@painted_wooden_sofa'
_CUPBOARD = '@painted_wooden_cabinet'
_BOOKCASE = '@wooden_bookshelf_worn'
_CABINET = '@vintage_cabinet_01'
_VASE = '@ceramic_vase_01'
_FILM_TABLE_TOP = _top(143, 133, 83)


ROOMS = {
    5: {
        'title': '六十年代 · 窗边读书',
        'palette': ((.55, .475, .355), (.157, .094, .051), (.084, .205, .130)),
        'props': [
            # Homework desk, west bookcase and the wall-length family console.
            (_DESK, .285, .742, 0, 153, 87),
            (_DESK_CHAIR, .288, .666, 0, 54, 5),
            (_OPEN_BOOK, .267, .741, _desk_top(153), 34, -12),
            (_book(3), .295, .743, _desk_top(153), 22, 12),
            ('@vintage_oil_lamp', .324, .744, _desk_top(153), 17, -9),
            (_MUG, .310, .723, _desk_top(153), 11, 18),
            (_BOOKCASE, .103, .748, 0, 127, 90),
            (_BASKET, .169, .689, 0, 49, 17),
            (_CONSOLE, .298, .904, 0, 151, 0),
            (_FRAME, .266, .903, _console_top(151), 19, -7),
            (_book(6), .298, .907, _console_top(151), 25, 5),
            (_VASE, .330, .901, _console_top(151), 23, 13),
            # A window bench, tea and a book make a second reading setting.
            (_SOFA, .795, .891, 0, 181, 180),
            (_TEA, .792, .754, 0, 112, 5),
            (_book(8), .775, .750, _tea_top(112), 23, 16),
            (_MUG, .808, .750, _tea_top(112), 13, -24),
            (_CHAIR, .670, .765, 0, 53, 93),
            (_CUPBOARD, .922, .684, 0, 99, -90),
            # Letter desk on the opposite side of the cross.
            (_NARROW, .749, .283, 0, 139, 91),
            (_DESK_CHAIR, .747, .361, 0, 51, 173),
            (_PHOTO, .722, .283, _narrow_top(139), 21, -10),
            (_book(10), .750, .281, _narrow_top(139), 24, 15),
            (_MUG, .778, .283, _narrow_top(139), 12, 0),
            (_STOOL, .653, .169, 0, 47, 13),
            (_BASKET, .861, .189, 0, 47, 11),
            # Window-side storage and a lower keepsake surface by the entrance.
            (_CUPBOARD, .100, .281, 0, 114, 90),
            (_CHEST, .163, .134, 0, 85, 7),
            (_CONSOLE, .289, .133, 0, 146, 0),
            (_FRAME, .260, .132, _console_top(146), 19, 8),
            (_book(12), .293, .135, _console_top(146), 24, -12),
            (_POT, .320, .131, _console_top(146), 29, 18),
            (_BENCH, .306, .302, 0, 111, -5),
        ],
    },
    6: {
        'title': '七十年代 · 搪瓷饭桌',
        'palette': ((.440, .515, .420), (.270, .230, .174), (.384, .135, .076)),
        'props': [
            # An L-shaped cooking area, with fuel and water away from entrances.
            (_STOVE, .133, .765, 0, 81, 90),
            (_BUCKET, .154, .690, 0, 42, -21),
            (_CUPBOARD, .106, .908, 0, 119, 90),
            (_CONSOLE, .273, .892, 0, 172, 0),
            ('@modified_thermos', .229, .892, _console_top(172), 18, -14),
            (_BOARD, .259, .889, _console_top(172), 34, 2),
            (_GREENS, .285, .890, _console_top(172), 27, -6),
            (_MUG, .312, .889, _console_top(172), 11, 16),
            (_BASKET, .359, .806, 0, 55, 18),
            (_POT, .289, .742, 0, 52, -9),
            (_STOOL, .209, .748, 0, 47, 14),
            # Dinner table: plates laid around a complete enamel pot.
            (_TEA, .750, .277, 0, 141, 2),
            (_CHAIR, .671, .272, 0, 49, -86),
            (_CHAIR, .831, .279, 0, 51, 94),
            (_STOOL, .748, .195, 0, 46, 11),
            (_STOOL, .754, .355, 0, 44, -17),
            ('@pot_enamel_01', .755, .271, _tea_top(141), 34, -10),
            (_BOWL, .721, .276, _tea_top(141), 17, 0),
            (_EGG, .749, .302, _tea_top(141), 25, 7),
            (_GREENS, .774, .295, _tea_top(141), 25, -7),
            (_CHOPSTICKS, .721, .297, _tea_top(141), 21, 11),
            (_MUG, .782, .257, _tea_top(141), 11, 19),
            # Pantry against the opposite side, with an extra bench for gathering.
            (_CUPBOARD, .903, .874, 0, 126, -90),
            (_CONSOLE, .728, .882, 0, 148, 180),
            (_POT, .698, .883, _console_top(148), 33, 19),
            (_VASE, .746, .881, _console_top(148), 27, -8),
            (_CRATE, .856, .728, 0, 64, 11),
            (_BENCH, .693, .729, 0, 131, -4),
            # A separate washing and drying surface near the side wall.
            (_CABINET, .106, .273, 0, 115, 90),
            (_CONSOLE, .259, .157, 0, 148, 0),
            (_BASIN, .241, .158, _console_top(148), 39, 6),
            (_BOWL, .281, .155, _console_top(148), 17, -8),
            (_BUCKET, .184, .251, 0, 46, -7),
            (_BASKET, .324, .288, 0, 44, 11),
        ],
    },
    7: {
        'title': '七十年代末 · 缝纫与远行',
        'palette': ((.515, .417, .390), (.207, .123, .073), (.304, .104, .135)),
        'props': [
            # Sleeping area with a bedside clock, family photograph and cushions.
            ('@vintage_day_bed', .794, .832, 0, 208, -3),
            (_TEA, .667, .827, 0, 68, -2),
            ('@alarm_clock_01', .658, .825, _tea_top(68), 17, -10),
            (_FRAME, .677, .830, _tea_top(68), 17, 6),
            (_CUSHION, .775, .712, 0, 49, -19),
            (_CUSHION, .812, .712, 0, 49, 9),
            (_CABINET, .906, .671, 0, 106, -90),
            (_BASKET, .831, .666, 0, 47, 14),
            # Letter-writing zone and a shelf reachable from the main aisle.
            ('@refined_sewing', .258, .761, 0, 0, 0),
            (_NARROW, .282, .620, 0, 112, 0),
            (_CHAIR, .256, .684, 0, 52, 173),
            (_OPEN_BOOK, .263, .620, _narrow_top(112), 31, 9),
            (_PHOTO, .282, .620, _narrow_top(112), 20, -14),
            ('@Camera_01', .304, .620, _narrow_top(112), 20, 12),
            (_BOOKCASE, .105, .716, 0, 107, 90),
            (_CUPBOARD, .130, .893, 0, 112, 90),
            (_CONSOLE, .300, .904, 0, 143, 0),
            (_VASE, .270, .905, _console_top(143), 25, -14),
            (_book(9), .302, .905, _console_top(143), 23, 7),
            (_FRAME, .330, .905, _console_top(143), 20, 18),
            # The packed chest and a small landing surface sit together.
            (_CHEST, .793, .238, 0, 101, -14),
            (_CABINET, .899, .230, 0, 115, -90),
            (_STOOL, .680, .318, 0, 45, 18),
            (_TEA, .711, .186, 0, 77, 3),
            (_book(7), .699, .186, _tea_top(77), 22, 14),
            (_FRAME, .720, .186, _tea_top(77), 18, -9),
            (_BASKET, .866, .335, 0, 47, -13),
            # A quiet seat and keepsakes on the third wall.
            (_SOFA, .188, .312, 0, 164, -3),
            (_TEA, .283, .308, 0, 82, -5),
            (_book(11), .275, .306, _tea_top(82), 23, 12),
            (_MUG, .293, .308, _tea_top(82), 12, 25),
            (_CONSOLE, .266, .136, 0, 152, 0),
            (_LANTERN, .230, .136, _console_top(152), 14, 2),
            (_PHOTO, .269, .134, _console_top(152), 19, -11),
            (_POT, .302, .136, _console_top(152), 31, 11),
        ],
    },
    8: {
        'title': '八十年代 · 电视与磁带',
        'palette': ((.374, .455, .462), (.254, .160, .082), (.438, .208, .070)),
        'props': [
            # The screen, woven rug and long wooden sofa form one family space.
            (_TEA, .756, .902, 0, 112, 3),
            ('@Television_01', .756, .902, _tea_top(112), 57, 180),
            (_RUG, .764, .778, 0, 245, -8),
            (_SOFA, .762, .661, 0, 190, 0),
            (_ARMCHAIR, .895, .758, 0, 83, 92),
            (_ARMCHAIR, .641, .767, 0, 76, -82),
            (_TEA, .772, .769, 0, 103, 4),
            ('@tea_set_01', .764, .768, _tea_top(103), 51, -4),
            (_book(13), .790, .772, _tea_top(103), 20, 14),
            (_CABINET, .914, .888, 0, 106, -90),
            # Cassette listening by the window, across from the television.
            (_CONSOLE, .251, .897, 0, 166, 0),
            ('@portable_cassette_player', .250, .898, _console_top(166), 26, -8),
            (_FAN, .216, .895, _console_top(166), 27, 26),
            (_book(6), .278, .896, _console_top(166), 20, 16),
            (_PHOTO, .293, .895, _console_top(166), 15, -13),
            (_CHAIR, .247, .810, 0, 51, 173),
            (_CUPBOARD, .103, .766, 0, 112, 90),
            (_CRATE, .349, .808, 0, 67, 14),
            (_BENCH, .252, .681, 0, 127, -4),
            # An 8 mm home-film corner with a camera and loose photographs.
            ('@wooden_table_03', .259, .233, 0, 143, 2),
            ('@filmstrip_projector_8mm', .245, .231, _FILM_TABLE_TOP, 41, -8),
            ('@Camera_01', .284, .232, _FILM_TABLE_TOP, 23, 15),
            (_PHOTO, .274, .243, _FILM_TABLE_TOP, 19, -7),
            (_STOOL, .253, .325, 0, 46, 18),
            (_CHAIR, .335, .230, 0, 50, -82),
            (_BASKET, .153, .216, 0, 45, -5),
            (_BOOKCASE, .112, .111, 0, 102, 90),
            # A final family-photo console and a separate chair by the entrance.
            (_CONSOLE, .762, .127, 0, 148, 180),
            (_FRAME, .731, .126, _console_top(148), 20, 175),
            (_VASE, .758, .128, _console_top(148), 24, 172),
            (_FRAME, .791, .128, _console_top(148), 18, -168),
            (_CABINET, .908, .206, 0, 114, -90),
            (_CHAIR, .658, .255, 0, 51, -19),
            (_BASKET, .811, .294, 0, 50, 10),
        ],
    },
}

