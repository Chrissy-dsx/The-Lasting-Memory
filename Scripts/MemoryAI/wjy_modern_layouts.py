"""Present-day layouts for the four-sided WJY room templates.

Prop entries contain (asset, room x, room y, bottom cm, plan size cm, yaw).
The builder places each mesh by its bounds, and resolves @aliases. Zero plan
size retains the mesh scale. Height is relative to the finished floor.
"""

_FJH = '/Game/FJHcomponent/Props/'
_WJY = '/Game/WJYcomponent/roomWJY1components/'
_MESHES = _WJY + 'Meshes/SM_WJY_'

_MUG = _MESHES + 'EnamelMug'
_PHOTO = _MESHES + 'PhotoFrame'
_NOTEBOOK = _MESHES + 'SchoolBook'
_PAPER = _MESHES + 'PaperSheet'
_BASKET = _WJY + 'PolyHaven/wicker_basket_01/Meshes/SM_PH_wicker_basket_01'
_BOWL = _FJH + 'rice_bowl/rice_bowl/StaticMeshes/rice_bowl'
_GREENS = _FJH + 'plate_greens/plate_greens/StaticMeshes/plate_greens'
_BOARD = _FJH + 'kitchen/cutting-board/StaticMeshes/cutting-board'
_KETTLE = _WJY + 'Meshes/SM_WJY_Kettle'


ROOMS = {
    9: {
        'title': '当代客厅 · 电视和家人合照',
        'palette': ((.70, .76, .67), (.52, .37, .25), (.16, .36, .28)),
        'props': [
            # The sofa and television face across a conversation area. A second,
            # smaller reading group sits across the east-west circulation spine.
            ('@sofa_03', .330, .177, 0, 225, 0),
            ('@modern_wooden_cabinet', .330, .351, 0, 190, 180),
            ('@flat_tv', .330, .351, 53, 146, 0),
            (_PHOTO, .380, .351, 53, 14, -6),
            ('@side_table', .330, .269, 0, 0, 3),
            (_MUG, .323, .267, 58, 12, 24),
            ('@smartphone', .337, .270, 58, 0, -18),
            ('@modern_arm_chair_01', .651, .297, 0, 91, -100),
            ('@side_table', .716, .310, 0, 0, 0),
            ('@desk_lamp', .711, .306, 58, 0, 16),
            (_NOTEBOOK, .723, .317, 58, 25, -13),
            ('@calathea_orbifolia_01', .798, .191, 0, 125, -14),
        ],
    },
    10: {
        'title': '家常厨房 · 电饭锅旁的晚餐',
        'palette': ((.82, .79, .68), (.36, .43, .46), (.24, .51, .46)),
        'props': [
            # One appliance wall and a separate laid table make the room read
            # as a kitchen without running counters into its connector lanes.
            ('@kitchen_counter', .687, .765, 0, 0, 0),
            ('@fridge', .793, .770, 0, 0, 0),
            ('@rice_cooker', .651, .766, 90, 0, -8),
            (_BOARD, .687, .768, 90, 38, 6),
            (_KETTLE, .339, .296, 74, 24, -20),
            (_BASKET, .630, .679, 0, 54, 17),
            ('@dining_table', .300, .277, 0, 190, 0),
            ('@dining_chair', .270, .211, 0, 0, 174),
            ('@dining_chair', .329, .209, 0, 0, 188),
            ('@dining_chair', .269, .344, 0, 0, -6),
            ('@dining_chair', .330, .343, 0, 0, 9),
            (_BOWL, .274, .272, 74, 16, -7),
            (_GREENS, .300, .276, 74, 25, 11),
            (_BOWL, .327, .279, 74, 16, 18),
            (_MUG, .316, .262, 74, 11, -31),
        ],
    },
    11: {
        'title': '照护卧室 · 一周的药盒',
        'palette': ((.65, .75, .81), (.48, .37, .27), (.19, .39, .45)),
        'props': [
            # This is a home bedroom: wheelchair and day-of-week pill box sit
            # beside ordinary personal objects, with room for a visitor.
            ('@bed', .269, .716, 0, 0, 0),
            ('@side_table', .176, .721, 0, 0, 0),
            ('@medical_box', .168, .720, 58, 25, 8),
            ('@pillbox', .184, .724, 58, 0, -9),
            ('@side_table', .359, .715, 0, 0, 0),
            ('@desk_lamp', .354, .712, 58, 0, -15),
            (_MUG, .366, .720, 58, 12, 27),
            ('@wheelchair_01', .374, .811, 0, 92, -16),
            ('@modern_wooden_cabinet', .270, .850, 0, 150, 0),
            ('@air_purifier', .657, .217, 0, 0, 2),
            ('@dining_chair', .755, .302, 0, 0, -96),
            ('@side_table', .701, .282, 0, 0, 0),
            (_PHOTO, .704, .289, 58, 15, -13),
            (_PAPER, .697, .274, 58, 16, 13),
            (_BASKET, .191, .795, 0, 47, 27),
        ],
    },
    12: {
        'title': '家庭书房 · 视频通话和相片整理',
        'palette': ((.77, .71, .78), (.39, .27, .20), (.47, .22, .15)),
        'props': [
            # A digital call station diagonally opposite a paper archive table.
            ('@work_desk', .704, .291, 0, 0, 0),
            ('@dining_chair', .700, .350, 0, 0, -5),
            ('@tablet', .682, .291, 74, 0, -5),
            ('@smartphone', .700, .278, 74, 0, 14),
            ('@desk_lamp', .733, .296, 74, 0, -12),
            (_NOTEBOOK, .708, .296, 74, 29, 7),
            (_MUG, .721, .279, 74, 10, 24),
            ('@work_desk', .282, .713, 0, 0, 0),
            ('@dining_chair', .253, .772, 0, 0, 6),
            ('@dining_chair', .310, .772, 0, 0, -7),
            (_NOTEBOOK, .263, .716, 74, 34, -8),
            (_PAPER, .286, .704, 74, 16, 12),
            (_PHOTO, .307, .715, 74, 18, 5),
            (_PAPER, .286, .723, 74, 16, -19),
            (_BASKET, .364, .773, 0, 49, -15),
            ('@modern_wooden_cabinet', .162, .805, 0, 142, 0),
        ],
    },
}



ROOMS[9]['props'] += [
    ('@modern_arm_chair_01', .218,.733,0,95,6),
    ('@side_table', .299,.729,0,0,0),
    ('@desk_lamp', .299,.729,58,0,10),
    ('@modern_wooden_cabinet', .256,.831,0,184,0),
    (_PHOTO, .275,.830,51,15,0),
    ('@dining_chair', .803,.739,0,0,90),
    ('@side_table', .758,.746,0,0,0),
    (_MUG, .758,.744,58,12,0),
]
ROOMS[10]['props'] += [
    ('@modern_wooden_cabinet', .247,.779,0,177,0),
    (_BOWL, .227,.778,50,16,20),
    (_GREENS, .250,.779,50,21,5),
    ('@dining_chair', .246,.706,0,0,180),
    ('@work_desk', .755,.224,0,0,0),
    (_BOWL, .725,.224,74,16,-7),
    (_MUG, .782,.223,74,10,12),
    ('@dining_chair', .757,.288,0,0,2),
]
ROOMS[11]['props'] += [
    ('@modern_arm_chair_01', .249,.218,0,100,-6),
    ('@side_table', .319,.225,0,0,0),
    (_NOTEBOOK, .319,.225,58,22,8),
    ('@modern_wooden_cabinet', .748,.793,0,171,0),
    (_PHOTO, .778,.792,48,16,6),
    ('@air_purifier', .812,.720,0,0,4),
]
ROOMS[12]['props'] += [
    ('@modern_arm_chair_01', .204,.250,0,98,0),
    ('@side_table', .268,.256,0,0,0),
    (_NOTEBOOK, .265,.255,58,23,-11),
    ('@desk_lamp', .280,.256,58,0,0),
    ('@modern_wooden_cabinet', .748,.804,0,178,180),
    (_PHOTO, .775,.805,50,18,175),
    (_BASKET, .812,.736,0,51,12),
]

