"""84-编号表/印记表.csv 的编号与名称。未确认的编号仅记日志。"""
NAMES = {
    1: '抗性',
    2: '精灵护盾',
    3: '精灵护罩',
    4: '神耀能量',
    5: '精灵狂暴',
    6: '黑暗之种',
    7: '自然祝福',
    8: '神圣印记',
    9: '蓄力',
    10: '地葬秘法',
    11: '瀚海秘法',
    12: '混沌秘法',
    13: '幻境秘法',
    14: '天玄秘法',
    15: '时空秘法',
    16: '圣念',
    17: '邪念',
    18: '裂痕',
    19: '圣剑',
    20: '处决印记',
    21: '堕恶神祇',
    22: '失心迷阵',
    23: '凄骨之印',
    24: '龙胆',
    25: '灭神之箭',
    26: '天雷银椋',
    27: '未来奇点',
    28: '技能解析',
    29: '爵刻',
    30: '永昌玺',
    31: '君临天下',
    32: '霜寒封印',
    33: '辛之印记',
    34: '灵烁之箭',
    35: '胜天之力',
    36: '回能',
    37: '失能',
    38: '圣辉之羽',
    39: '圣雷华冠',
    40: '挫折预言',
    41: '迷失预言',
    42: '凯旋预言',
    43: '回体',
    44: '失体',
    45: '拥君之盾',
    46: '绝缘之罩',
    47: '力量',
    48: '红色龙鳞',
    49: '黄色龙鳞',
    50: '蓝色龙鳞',
    51: '白色龙鳞',
    52: '北冥之刃',
    53: '北冥狂刃',
    54: '强击形态',
    55: '无罔形态',
    56: '威破形态',
    57: '法天象地·圣',
    58: '法天象地·君',
    59: '谧夜之幕',
    60: '异常免疫',
    61: '星皇之赐',
    62: '星皇之佑',
    63: '刻',
    64: '痕',
    65: '诡符',
    66: '堕龙残怨',
    67: '黯龙余恨',
    68: '圣谕形态',
    69: '邪魇形态',
    70: '圣告',
    71: '邪诲',
    72: '暗影护盾',
    73: '幽冥之盾',
    74: '天霆之律',
    75: '空妄诗章',
    76: '绿茵庇护',
    77: '命起',
    78: '魂落',
    79: '未来链接',
    80: '未来指令',
    81: '碧叶猛毒',
    82: '烛',
    83: '灵茉之芯',
    84: '芳馨祝福',
    85: '窥目',
    86: '战意',
    87: '命运庇护',
    88: '回命',
    89: '失命',
    90: '晦暗之因',
    91: '秽黯之根',
    92: '佑灵灼火',
    93: '德莱赫默',
    94: '星执',
    95: '星执者',
    96: '星芳之缠',
    97: '星海之浸',
    98: '星火之灼',
    99: '浪潮聚焦',
    100: '异常免疫',
    101: '蚩庸之锁',
    102: '星盘',
    103: '光辉能量',
    104: '命运晨星',
    105: '灵籁泳馆',
    106: '星璨舞台',
    107: '支援',
    108: '永恒之水',
    109: '蚀砚之泪',
    110: '寂杀之魄',
    111: '肃霜之禁',
    112: '炙光火种',
    113: '支援',
    114: '神羽',
    115: '狩杀之魂',
    116: '狩杀之的',
    117: '琼花仙荼',
    118: '雷辰',
    119: '觉醒',
    120: '武道',
    121: '魔王咒怨',
    122: '希望之花',
    123: '希望',
    124: '痴愚',
    125: '封邪之嶂',
    126: '留魂之蛊',
    127: '算力',
    128: '灼阳之焰',
    129: '入魅',
    130: '逆命之威',
    131: '荒古之慑',
    132: '赛博共振器',
    133: '英雄之耀',
    134: '亮节',
    135: '威怯',
    136: '武诛',
    137: '英雄之诫',
    138: '和平对抗',
    139: '金祖之龍',
    140: '玄源之㡣',
    141: '曝',
    142: '唱词',
    143: '苍茫树海',
    144: '幕',
    145: '虚之彩',
    146: '符文咒印',
    147: '旧日之晷',
    148: '宙变之殢',
    149: '虚饰弧光',
    150: '百天浮世络',
    151: '态',
    152: '风龙结',
    153: '神惧劫炎',
    154: '暖雪',
    155: '宁界之律',
    156: '琼华之庇',
    157: '天之门',
    158: '地之门',
    159: '神之门',
    160: '黯穹之尘',
    161: '群芳加护',
    162: '群辉加护',
    163: '天在此',
    164: '音符',
    165: '金色龙鳞',
    166: '玄色龙鳞',
    167: '缚神结界',
    168: '邪龙之噬',
    169: '鬼祰·魑',
    170: '鬼祰·魅',
    171: '鬼祰·魍',
    172: '鬼祰·魉',
    173: '四杀鬼囹',
    174: '九劫之痕',
    175: '百炼之炎',
    176: '九劫之痕',
    177: '百炼之炎',
    178: '黄金万象',
    179: '异常免疫',
    180: '渐烬',
    181: '天烬海',
    182: '骑士决斗',
    183: '骑士决斗·落败',
    184: '骑士决斗·落败',
    185: '事象观测',
    186: '血月',
    187: '寒月',
    188: '四象门',
    189: '咽咎尸骸',
    190: '命世之岐',
    191: '阴冥之择',
    192: '蜃楼',
    193: '蜃都',
    194: '神圣之霆',
    195: '荣光之裁',
    196: '金之肃革',
    197: '木之伸曲',
    198: '水之掩藏',
    199: '火土之烈岩',
    200: '法之意念',
    201: '冰呪',
    202: '执行者',
    203: '不武',
    204: '胜之道',
    205: '辰律',
    206: '辰律',
    207: '讨',
    208: '连诛',
    209: '熔之加护',
    210: '霜之加护',
    211: '灿之加护',
    212: '混沌魔眼',
    213: '堕灵神谕',
    214: '八方真武帝',
    215: '八方真武帝',
    216: '弥沦之镜',
    217: '没夜之月',
    218: '气吞山河',
    219: '不武',
    220: '副位·帝皇之御',
    221: '副位·帝皇之钺',
    222: '案件',
    223: '谋死',
    224: '巫祖之眸',
    225: '嫉妒',
    226: '神魂之器',
    227: '神途之熠',
    228: '奈落伏尸',
    229: '天机',
    230: '洞天机',
    231: '帽子',
    232: '变天机',
    233: '循天机',
    234: '狂怒之雷',
    235: '鸣銮之罚',
    236: '神代禁忌元素',
    1000: '折叠icon',
}

# 每行依据为上述原表同编号的说明和 engine-next-75/resources 下读写点。
# mark 用 Mark(id,name,count)，其他项按原插件的作用域分开。
RULES = {}
def register(code,store,key,source,name=None,owner=0):
    RULES[code]=dict(code=code,store=store,key=key,name=name or NAMES[code],basis=source,owner=owner)

register(6,'mark',116,'add13_dark.h seed，soul_lib/add13_dark.cpp 四轮成熟扣 PP')
register(7,'team',4693300,'monika_runtime.h kMoniPubNz，旧版自然祝福，不混用宁界之律',owner=3711)
register(21,'mark',459,'soul_lib/add15_loki.cpp layers，登场按层数获得盾罩')
register(40,'flag',209801,'soul_lib/add15_frigg.cpp setback，下一攻击不计本系和克制')
register(41,'flag',209802,'soul_lib/add15_frigg.cpp confuse，属性技能双倍 PP 和混乱')
register(42,'flag',209803,'soul_lib/add15_frigg.cpp triumph，击败后回满体力与 PP')
register(63,'flag',227,'swarm66F_marks.h cut，攻击消耗刻并附痕')
register(64,'flag',228,'swarm66F_marks.h trace，零威力攻击失效')
register(85,'flag',221601,'soul_lib/swarm66E.cpp eye，佩洛瑟斯受击、攻击后的异常转换')
register(86,'soul',2217,'burn_trio_runtime.h kXitaoZhanYiStacksKey，固粉减伤及攻击增伤')
register(87,'soulflag',2218,'burn_trio_runtime.h kXitaoDestinyGuardKey，战意触发的异常抗性旗')
register(90,'mark',260,'add13_dark.h cause，soul_lib/add13_dark.cpp 成长吸 PP')
register(91,'mark',261,'add13_dark.h root，秽黯之根最高五层，攻击附真伤')
register(96,'mark',268,'swarm66A.h vine，soul_lib/swarm66A.cpp 受击火系解除')
register(97,'mark',269,'swarm66A.h sea，soul_lib/swarm66A.cpp 属性无效、草系解除')
register(98,'mark',270,'swarm66A.h flame，soul_lib/swarm66A.cpp 禁疗、水系解除')
register(101,'mark',0,'mistike_runtime.h mistike_lock_name，三层锁与命中修正')
register(105,'mark',196401,'swarm66E_field.h pool，蒂朵泳馆场地与舞台互斥')
register(106,'mark',196402,'swarm66E_field.h stage，蒂朵舞台场地与泳馆互斥')
register(109,'tear',4690200,'nutao_runtime.h nutao_tears 读取对手来源槽，三滴封盾、四滴破免')
register(110,'mark',471,'add08_common.h change，寂杀上限三道')
register(111,'mark',472,'add08_common.h grantFrost，肃霜伤害上限随换人转移')
register(114,'stride',1023460005,'soul_lib/k415_aura_lowhp_family.cpp k2346Feather，每方步长16，神羽消耗回复')
register(121,'curse',990237801,'curse_stack.h CurseState.stacks，十层免控')
register(125,'team',4691000,'diwang_runtime.h kDiwangPubZhang，莱茵哈特持有的嶂',owner=3516)
register(126,'slot',4691100,'diwang_runtime.h diwang_gu_key，按双方与持有槽记录四只蛊')
register(127,'stage',241401,'soul_lib/jiyuan_ds001_4797.cpp 算力每轮消耗50，on_stage_storage',owner=4797)
register(131,'mark',468,'add02_ancient.h aweId，最高五层，下场由接替者受伤')
register(133,'soul',243601,'wuji_shengwu_runtime.h kWujiYaoltKey，英雄之耀下场保留',owner=4800)
register(134,'expiry',243602,'wuji_shengwu_runtime.h kWujiLiangjieKey，亮节绝对失效轮')
register(135,'expiry',243603,'wuji_shengwu_runtime.h kWujiWeiqieKey，威怯绝对失效轮')
register(136,'expiry',243604,'wuji_shengwu_runtime.h kWujiWuzhuKey，武诛绝对失效轮')
register(147,'team',4680000,'oracle_runtime.h kOraclePubSundial，古王持有日晷下场保留',owner=4125)
register(148,'team',4680100,'oracle_runtime.h kOraclePubZhie，持有方宙变之殢下场清零')
register(149,'mark',462,'soul_lib/add15_loki.cpp arc，攻击伤害低于弧光时消耗体力')
register(155,'law',4693000,'monika_runtime.h moni_set_law，五道时保护场下并切换系别',owner=3711)
register(156,'retain',4693100,'monika_runtime.h moni_bi_active_layers，逐宠清 PP 留点')
register(161,'mark',0,'soul_lib/yulimit_1950.h 群芳叠层，死亡消耗并恢复后备 PP')
register(162,'mark',0,'soul_lib/k415_aura_lowhp_family.cpp kAuraMarkName，消耗记录伤害')
register(180,'mark',527,'add19_state.h 渐烬计数与天烬海分开，soul_lib 中按五层计先制')
register(181,'sea',528,'add19_state.h sea_level，队伍天烬海只在当前宠展示')
register(182,'flag',524,'add19_state.h duel，骑士决斗中第五技能限制')
register(183,'flag',525,'add19_state.h duel，与184说明完全相同，落败状态无层数')
register(184,'mark',525,'add19_state.h duel，同一落败状态的显示层数版本')
register(201,'mark',567,'swarm66A.h curse，冰呪按剩余回合计')

# 91：三局 2504、2407、2505 及 2595。层数与特殊值、剩余回合、枚举分别转换。
register(33,'xin',135701,'add07_xin.cpp，3788 倒下给本队 3 回合，日期记在宿主')
for code,key in ((48,4501),(49,4502),(50,4503)):
    register(code,'soulflag',key,'add14_scales.h，4500 红黄蓝三鳞下场保留',owner=4500)
register(60,'guard',60,'印记表 60，本队剩余次免；add20_xuan.h 的玄武 2553 也会提供')
register(120,'way',990112951,'gaia_wudao_runtime.h，三道位为 0/1/2，实况 1/2/4',owner=4766)
register(129,'charm',13749,'add02_charm.h，入魅只替换执行技，不改原槽')
register(130,'soul',242701,'add02_ancient.h，乔列尼德的 Will 下场保留',owner=3524)
register(143,'tree',21901100,'add01_tree.h，临时上限在 sp，lv 为 0 仍然有效')
register(189,'remains',2526,'add06_3847.cpp，咽咎尸骸是阵亡的额外精灵',owner=3847)
register(207,'stage',255207,'add20_rong.h，讨随在场清除')
register(208,'soul',255208,'add20_rong.h，连诛跟随持有者')
for code in (209,210,211):
    register(code,'oscar',255603,'add10_oscar.cpp 的失效位依次对应熔、霜、灿。1 有效，2 已消耗')
register(218,'soul',571,'add20_xuan.h，气吞山河跟随玄武，上限 5',owner=4995)
register(79,'soul',990219701,'future_link.h 的 kFutureLinkLevelKey，斯布林蒂的未来链接随持有者')
register(30,'soul',205700,'add05_emperor.h，嬴政登场覆盖永昌玺方数',owner=4468)
register(51,'stage',4504,'add14_scales.h，白色龙鳞剩余次数在场保存',owner=4500)
register(214,'stage',572,'add20_xuan.h，八方真武帝的图标只证明当下生效',owner=4995)

register(100,'single_guard',2260,'wuxiang_2260.cpp，使用非零 PP 技能提供一次在场异常免疫',owner=4661)
register(104,'soul',229100,'add17_ophelia.cpp，命运晨星按奥菲利娅本体存储',owner=4706)
register(113,'support',229100,'add17_ophelia.cpp，神谕版余下支援次数与命运晨星互补')

# 108. 61 由 903 的行动末监听发放，62 复用同一对免疫票，绝不再加一份。
register(62,'star_bless',903,'名词408、魂印2552，副位在时冻结，roster_field.cpp')
register(61,'star_gift',903,'名词407，仅按公开图标在行动后回血，已见903时去重')
register(95,'star_energy',223402,'印记95，解放后生效的星执者能量')
register(94,'star_record',223401,'107号、名词264，add10_star.cpp 的唯一最高异常抗性')
register(195,'judgment',2532,'名词547，gelaorui_runtime.h 的在场视图与2532抵消免攻共用')
register(194,'team',4692000,'名词546，gelaorui_runtime.h 的神圣之霆按方记录',owner=4004)

STAR_STATUS = {1:'麻痹',2:'中毒',3:'烧伤',5:'寄生',6:'冻伤',7:'害怕',8:'疲惫',9:'睡眠',
               10:'石化',11:'混乱',12:'衰弱',14:'易燃',15:'狂暴',16:'冰封',17:'流血',
               20:'瘫痪',21:'失明',23:'焚烬',24:'诅咒',28:'感染',29:'束缚',30:'失神',
               31:'沉默',32:'臣服',33:'凝滞'}

# 1227 清单余项。70 在词条234和插件中写作「圣诰」。
register(70,'soul',214802,'add05_rules.h holy，受击者持有，红伤超过技能威力消耗一层')
register(45,'yue',2107209,'add16_yue.h shield，图标的50是增幅，盾值另由2595报告',owner=4510)
register(160,'stage',2439,'add03_dust.h，攻击命中时消耗，在场持有',owner=4354)
register(46,'yue',2107210,'add16_yue.h hood，25是粉伤增幅，护罩余额独立',owner=4510)
register(68,'form',214800,'add05_forms.cpp 圣谕形态，枚举0',owner=4554)
register(69,'form',214800,'add05_forms.cpp 邪魇形态，枚举1',owner=4554)
register(227,'light',3311040,'圣光灵神篇sign:227，百位神灵系、十位累计解锁、个位当前层',owner=3311)
register(84,'soul',2215254,'add11_3613.cpp，受益者剩余回合，不重发盾和临时上限')

# 108 池内其余编号。只有归属、载荷和读写口都明确才同步。形态不得互相清空。
register(4,'wing',8660001,'hamo_wing_runtime.h wing_adjust_layers，跨2层时同步两张免疫票',owner=2987)
register(24,'soul',20200177,'swarm66B_generals.cpp，赵云龙胆最多7枚',owner=4421)
register(27,'singularity',4450180,'add18_star.h，真实奇点最多三层，未来链接不重复加',owner=4450)
register(31,'stage',205704,'add05_emperor.cpp，君临天下自开启后倒计6回合',owner=4468)
for code in (52,53):
    register(code,'blade',2116002,'add16_blade.h，狂刃记录最后有效轮，北冥之刃为常态',owner=4515)
for code in (54,55,56):
    register(code,'blade_form',2116001,'add16_guang.cpp，霍光形态对应词条219/220/221，随本体',owner=4515)
register(59,'expiry',4329001,'add14_nyx.cpp，截止轮大于当前轮时有效',owner=4329)
register(65,'soul',213800,'add17_common.h，诡符随受术者保存')
register(66,'team',2141020,'add12_dragon.h，堕龙残怨按阵营保留',owner=3724)
register(67,'team',2141010,'add12_dragon.h，黯龙余恨按阵营保留',owner=3724)
register(71,'soul',214803,'add05_rules.h dark，受击者持有，和圣告独立')
register(77,'soul',990459921,'lingchao_layers.h，命起与魂落合计4',owner=4599)
register(78,'soul',990459922,'lingchao_layers.h，魂落与命起合计4',owner=4599)
register(80,'soul',2198000,'add16_orders.h，指令抵消崩溃，链接只参与计算',owner=4604)
register(82,'candle',221300,'add17_candle.cpp，1点燃限制对方，2熄灭强化自己',owner=4620)
register(83,'soul',2215253,'add11_shared.h，灵茉之芯0至3点',owner=3613)
register(107,'support',229100,'add17_ophelia.cpp，2291普通版四次，与神谕五次分开')
register(108,'team',4690000,'nutao_runtime.h，永恒之水达8道后锁定保留',owner=3740)
register(128,'stage',4219001,'add14_anka.cpp，进入灼阳时为1，消耗时为0',owner=4219)
register(132,'cyber',4816180,'add18_eve.cpp，关闭1、开启2对应阵营开关0、1')
register(141,'exposure',4697200,'meiheweite_bao_runtime.h，曝按阵营和受术者槽位')
register(142,'lyrics',4697000,'add09_songs.h，按十进制各位统计对应唱词，最多四句',owner=4853)
register(144,'curtain',48610000,'tudie_colors.h，1至5依次白红蓝黄黑，按持有方保存')
register(153,'stage',4875001,'yanshou_4875.cpp，神惧劫炎剩余回合',owner=4875)
for code in (169,170,171,172):
    register(code,'ghost',44441000+code-169,'bailuo_runtime.h，持有位与终止轮分列',owner=4444)
for code in (186,187):
    register(code,'moon',41470531+code-186,'add13_moon.h，全场唯一，存持有方1/2')
for code in (196,197,198,199):
    register(code,'element',253310+code-196,'add02_marks.h，阵营首槽保存五行印记终止轮')
register(200,'soul',4933041,'add04_armor.cpp，法之意念按本体持有',owner=4933)
register(204,'stage',990112958,'gaia_wudao_runtime.h，胜之道挡伤前生效',owner=4947)
register(216,'soul',2555,'add06_3432.cpp，弥沦之镜0至4面，累计伤害另记',owner=3432)
register(217,'team',2555740,'add06_moon.h，没夜之月随阵营倒计时')
register(222,'case_phase',992561100,'add19_state.h，案件1至5顺次起承转合无人生还')
register(226,'vessel',2567600,'swarm66C_vessel.h，1/3/7/15对应剩余一至四项',owner=13311)
register(229,'team',25770100,'swarm66B_huang.cpp，天机属于全队，上限7点')
register(230,'stage',257702,'swarm66B_huang.cpp，洞天机剩余次数',owner=4971)
register(232,'until',257703,'swarm66B.h，变天机含截止轮',owner=4971)
register(18,'mark',391,'add07_fatal.cpp，名词391/393至395，致命裂痕最多3层',name='致命裂痕')
register(93,'stage',4645,'crawford_runtime.h，四个构造各一位，下场清空',owner=4644)
for code in (38,39):
    register(code,'horse',2096195+code-38,'swarm66D.cpp 指定下回合生效，下场清空',owner=3670)
register(75,'poems',21751000,'kongyuan_runtime.h，读发布篇数，仅能用原命令补足，不能强行扣篇',owner=4586)
register(151,'mode',247807,'miaoshi_4872.cpp 慈态与怒态用1/2，官方展示2/3',owner=4872)
register(185,'stride',1025200001,'k412_random_pool_observation.cpp 初次观测，退出永不重入',owner=4915)
register(191,'choice',2545,'add11_3488.cpp 以携带技25803或25415区分，不覆盖实际观测到的第五招',owner=3488)
register(203,'team',990112981,'不灭战魂·盖亚篇 sign:203，gaia_buwu，记在被附加一方')
register(223,'murder',582,'add19_state.h，A至D对应名称不同的四项，按受术者持有')
register(233,'records',25770400,'swarm66B_huang.cpp，异常序号从1开始，记录后再登场双方免疫')
register(119,'awake',4441,'leichen_runtime.h、k448_leichen_engine.cpp，剩余觉醒轮数，免异常免降能力与免PP',owner=4765)
for code in (139,140):
    register(code,'dragons',2447,'add09_dragons.h，按额外精灵序号分开，1存活、2回归、0失去')
register(150,'silk',2478,'miaoshi_4872.cpp，百天浮世络按剩余轮同步免疫和反射，复制特性仍由魂印处理',owner=4872)
for code in (174,175,176,177):
    register(code,'pair',2511519+(code-174)%2,'add11_3407.cpp，在3407为本体层数，在接替者为剩余轮，保留原编号')
register(179,'personal',92204,'add04_light.cpp，本体下场保留的免异常次数，与全队和在场票分开')
register(215,'stage',572,'名词572，本编号不展示层数，只认本次亮起，与214不叠加',owner=4995)
