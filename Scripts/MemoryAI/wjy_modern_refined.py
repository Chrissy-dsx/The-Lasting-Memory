"""Detailed contemporary vignettes with four continuous connector approaches.

Each prop is (mesh or alias, normalized X, normalized Y, floor-relative Z in
cm, longest local XY dimension in cm, yaw). Zero size preserves native scale.
"""

_FJH = '/Game/FJHcomponent/Props/'
_WJY = '/Game/WJYcomponent/roomWJY1components/'
_MESH = _WJY + 'Meshes/SM_WJY_'
_BASKET = _WJY + 'PolyHaven/wicker_basket_01/Meshes/SM_PH_wicker_basket_01'
_BOWL = _FJH + 'rice_bowl/rice_bowl/StaticMeshes/rice_bowl'
_GREENS = _FJH + 'plate_greens/plate_greens/StaticMeshes/plate_greens'
_EGG = _FJH + 'plate_egg/plate_egg/StaticMeshes/plate_egg'
_FORK = _FJH + 'living/dinner-plate/StaticMeshes/dinner-plate_fork'
_PAN = _FJH + 'kitchen/frying-pan/StaticMeshes/frying-pan'
_GLASS = _FJH + 'living/dinner-plate/StaticMeshes/dinner-plate_glass'
_OPEN_BOOK = _FJH + 'storybooks/story_open_boat/StaticMeshes/story_open_boat'
_PAPER = _MESH + 'PaperSheet'
_MUG = _MESH + 'EnamelMug'


ROOMS = {
    9: {
        'title': '当代客厅 · 电视和家人合照',
        'palette': ((.72, .76, .68), (.49, .35, .24), (.16, .32, .24)),
        'props': [
            # Family seating uses the low-Y edge; the TV faces back into it.
            ('@sofa_03', .275, .062, 0, 246, 0),
            ('@modern_coffee_table_02', .275, .184, 0, 136, 0),
            ('@modern_wooden_cabinet', .275, .323, 0, 211, 180),
            ('@refined_tv', .275, .323, 59, 135, 180),
            ('@standing_picture_frame_01', .329, .320, 59, 17, 182),
            ('@side_table_01', .157, .083, 0, 53, 8),
            ('@ceramic_vase_01', .157, .083, 55, 16, 8),
            ('@side_table_01', .386, .080, 0, 50, -6),
            ('@desk_lamp_arm_01', .386, .080, 54, 31, -24),
            ('@refined_smartphone', .258, .180, 42, 15, 13),
            (_MUG, .290, .185, 42, 11, -12),
            (_OPEN_BOOK, .280, .176, 42, 24, 13),
            # A smaller conversation group faces inwards from the opposite edge.
            ('@sofa_02', .940, .246, 0, 202, 90),
            ('@modern_arm_chair_01', .683, .239, 0, 93, -90),
            ('@modern_coffee_table_02', .810, .246, 0, 112, 90),
            ('@tea_set_01', .810, .246, 38, 49, 90),
            ('@calathea_orbifolia_01', .920, .361, 0, 116, 90),
            # Reading and photos occupy the two upper corners without blocking
            # the middle opening. Bookcases and consoles are near the wall.
            ('@wooden_bookshelf_worn', .247, .954, 0, 134, 0),
            ('@modern_arm_chair_01', .231, .783, 0, 96, 135),
            ('@side_table_01', .303, .788, 0, 53, 0),
            ('@desk_lamp_arm_01', .294, .790, 54, 25, -10),
            ('@round_spectacles', .312, .785, 54, 14, 30),
            (_OPEN_BOOK, .304, .799, 54, 23, -14),
            (_BASKET, .319, .876, 0, 45, 12),
            ('@modern_wooden_cabinet', .796, .953, 0, 224, 180),
            ('@standing_picture_frame_01', .756, .953, 63, 19, 170),
            ('@standing_picture_frame_01', .779, .950, 63, 17, 183),
            ('@ceramic_vase_01', .844, .951, 63, 24, 14),
            ('@modern_arm_chair_01', .838, .758, 0, 95, 150),
            ('@side_table_01', .763, .757, 0, 51, 5),
            (_MUG, .763, .757, 54, 12, 27),
        ],
    },
    10: {
        'title': '家常厨房 · 电饭锅旁的晚餐',
        'palette': ((.81, .78, .69), (.36, .42, .44), (.21, .45, .41)),
        'props': [
            # A 4.5 m appliance run follows the upper-right half wall. Keep
            # the tall refrigerator away from the midpoint window opening.
            ('@refined_sink', .602, .962, 0, 0, 180),
            ('@electric_stove', .642, .962, 0, 0, 180),
            ('@modern_wooden_cabinet', .721, .960, 0, 196, 180),
            ('@refined_fridge', .808, .959, 0, 0, 180),
            ('@refined_rice_cooker', .700, .960, 55, 0, 172),
            (_GLASS, .744, .962, 55, 9, 0),
            ('@pot_enamel_01', .647, .969, 86, 21, 4),
            (_PAN, .637, .955, 86, 23, 168),
            (_BASKET, .877, .881, 0, 48, 11),
            # Main dining setting now extends into the interior without
            # occupying the 260 cm-wide pair of circulation spines.
            ('@dining_table', .299, .265, 0, 219, 0),
            ('@dining_chair_02', .266, .181, 0, 55, 0),
            ('@dining_chair_02', .332, .181, 0, 55, 0),
            ('@dining_chair_02', .264, .349, 0, 55, 180),
            ('@dining_chair_02', .333, .350, 0, 55, 180),
            (_BOWL, .267, .244, 85, 16, -8),
            (_BOWL, .334, .287, 85, 16, 11),
            (_GREENS, .291, .263, 85, 27, 15),
            (_EGG, .321, .261, 85, 25, -12),
            (_GLASS, .272, .283, 85, 9, 2),
            (_GLASS, .338, .250, 85, 9, 2),
            (_FORK, .278, .243, 85, 19, -7),
            (_FORK, .347, .286, 85, 19, 167),
            # Left-hand serving storage with an adjacent breakfast corner.
            ('@modern_wooden_cabinet', .235, .957, 0, 231, 180),
            ('@pot_enamel_01', .189, .957, 64, 30, 9),
            (_MUG, .214, .952, 64, 12, 5),
            ('@ceramic_vase_01', .281, .955, 64, 20, -4),
            ('@wooden_bookshelf_worn', .065, .805, 0, 130, 90),
            ('@side_table_01', .744, .257, 0, 65, 0),
            ('@dining_chair_02', .744, .313, 0, 56, 180),
            (_BOWL, .733, .255, 62, 16, 3),
            (_MUG, .754, .258, 62, 12, -15),
            ('@modern_wooden_cabinet', .950, .212, 0, 174, -90),
            ('@standing_picture_frame_01', .951, .238, 49, 15, -86),
        ],
    },
    11: {
        'title': '照护卧室 · 一周的药盒',
        'palette': ((.67, .74, .77), (.49, .39, .30), (.23, .42, .45)),
        'props': [
            # The bed's head meets the low-X half of the back wall. Provide a
            # transfer space on its right side and keep the wheel chair there.
            ('@refined_bed', .264, .927, 0, 0, 180),
            ('@side_table_01', .178, .944, 0, 53, 0),
            ('@medical_box', .170, .941, 54, 24, 7),
            ('@pillbox', .188, .948, 54, 21, -5),
            ('@side_table_01', .354, .944, 0, 53, 0),
            ('@desk_lamp_arm_01', .345, .940, 54, 25, 3),
            (_MUG, .364, .947, 54, 11, 19),
            ('@wheelchair_01', .365, .816, 0, 100, -31),
            ('@modern_wooden_cabinet', .065, .797, 0, 175, 90),
            ('@standing_picture_frame_01', .065, .762, 49, 17, 90),
            ('@ceramic_vase_01', .064, .827, 49, 20, 13),
            (_BASKET, .159, .827, 0, 53, -13),
            ('@modern_arm_chair_01', .208, .706, 0, 99, 15),
            ('@side_table_01', .290, .702, 0, 53, 0),
            (_OPEN_BOOK, .287, .705, 54, 28, -15),
            # Visiting/reading corner with familiar items, separate from care.
            ('@modern_arm_chair_01', .765, .226, 0, 101, -92),
            ('@side_table_01', .693, .226, 0, 54, 0),
            ('@standing_picture_frame_01', .699, .221, 55, 16, -12),
            ('@round_spectacles', .690, .236, 55, 15, 15),
            ('@desk_lamp_arm_01', .684, .220, 55, 24, -9),
            ('@wooden_bookshelf_worn', .927, .250, 0, 146, -90),
            ('@calathea_orbifolia_01', .891, .356, 0, 108, -6),
            ('@modern_wooden_cabinet', .793, .949, 0, 209, 180),
            ('@standing_picture_frame_01', .757, .950, 59, 18, 178),
            ('@standing_picture_frame_01', .781, .950, 59, 15, 189),
            ('@ceramic_vase_01', .834, .951, 59, 23, 20),
            ('@modern_arm_chair_01', .795, .790, 0, 98, 174),
            ('@side_table_01', .715, .798, 0, 51, -3),
            (_MUG, .715, .798, 53, 12, 11),
            (_BASKET, .264, .102, 0, 49, -10),
            ('@modern_wooden_cabinet', .230, .054, 0, 172, 0),
        ],
    },
    12: {
        'title': '家庭书房 · 视频通话和相片整理',
        'palette': ((.75, .70, .76), (.39, .28, .22), (.40, .22, .18)),
        'props': [
            # A large wood desk with a desk-sized display and phone; screen
            # looks toward the seated position on the high-Y side of the desk.
            ('@metal_office_desk', .756, .181, 0, 193, 0),
            ('@dining_chair_02', .757, .275, 0, 61, 180),
            ('@refined_laptop', .748, .176, 76, 38, 0),
            ('@refined_smartphone', .749, .199, 76, 16, 8),
            ('@desk_lamp_arm_01', .792, .177, 76, 36, 3),
            (_OPEN_BOOK, .716, .182, 76, 29, -12),
            ('@round_spectacles', .722, .202, 76, 15, 17),
            (_MUG, .788, .202, 76, 12, -12),
            ('@wooden_bookshelf_worn', .684, .056, 0, 130, 180),
            ('@wooden_bookshelf_worn', .779, .056, 0, 151, 180),
            ('@ceramic_vase_01', .889, .145, 0, 39, 17),
            # The archive table anchors the other side, with shared seating
            # and a continuous two-module book wall behind it.
            ('@dining_table', .257, .749, 0, 193, 0),
            ('@dining_chair_02', .226, .829, 0, 54, 180),
            ('@dining_chair_02', .286, .830, 0, 54, 180),
            (_OPEN_BOOK, .228, .744, 75, 29, -8),
            (_PAPER, .249, .764, 75, 20, 12),
            (_PAPER, .271, .737, 75, 22, -17),
            ('@standing_picture_frame_01', .292, .756, 75, 18, 181),
            ('@round_spectacles', .278, .770, 75, 15, 18),
            ('@wooden_bookshelf_worn', .186, .953, 0, 144, 0),
            ('@wooden_bookshelf_worn', .284, .953, 0, 149, 0),
            (_BASKET, .112, .822, 0, 48, -12),
            # Softer reading group along the other edge of the room.
            ('@modern_arm_chair_01', .131, .212, 0, 103, -85),
            ('@modern_coffee_table_02', .260, .219, 0, 106, 12),
            (_OPEN_BOOK, .249, .217, 38, 29, 11),
            ('@round_spectacles', .273, .223, 38, 14, -17),
            ('@side_table_01', .172, .125, 0, 53, 0),
            ('@desk_lamp_arm_01', .172, .125, 55, 29, -16),
            ('@modern_wooden_cabinet', .938, .800, 0, 202, -90),
            ('@ceramic_vase_01', .938, .761, 57, 18, 10),
            ('@standing_picture_frame_01', .938, .809, 57, 17, -97),
            ('@standing_picture_frame_01', .936, .833, 57, 19, -83),
            ('@modern_arm_chair_01', .789, .784, 0, 97, -96),
            ('@side_table_01', .713, .782, 0, 51, 0),
            (_MUG, .713, .782, 53, 12, 6),
        ],
    },
}
