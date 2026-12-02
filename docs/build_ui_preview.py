# -*- coding: utf-8 -*-
"""把界面截图与说明排版成 A4 文档（后续导出 PDF）。"""

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

CN_FONT = "微软雅黑"
INK = RGBColor(0x1F, 0x29, 0x37)
GRAY = RGBColor(0x6B, 0x72, 0x80)
LIGHT = RGBColor(0x9C, 0xA3, 0xAF)
BLUE = RGBColor(0x2F, 0x6F, 0xED)

PAGE_W = 16.6  # cm，正文可用宽度


# ---------------------------------------------------------------- 基础工具
def set_font(run, size=None, bold=None, color=None, name=CN_FONT):
    run.font.name = name
    run.font.element.rPr.rFonts.set(qn("w:eastAsia"), name)
    if size is not None:
        run.font.size = Pt(size)
    if bold is not None:
        run.bold = bold
    if color is not None:
        run.font.color.rgb = color
    return run


def para(container, text="", size=10.5, bold=False, color=INK, before=0, after=6,
         line=1.55, align=None, indent=None):
    p = container.add_paragraph()
    pf = p.paragraph_format
    pf.space_before = Pt(before)
    pf.space_after = Pt(after)
    pf.line_spacing = line
    if indent is not None:
        pf.first_line_indent = Pt(indent)
    if align is not None:
        p.alignment = align
    if text:
        set_font(p.add_run(text), size=size, bold=bold, color=color)
    return p


def rule(container, color="D8DEE9", size=6, space_before=6, space_after=10):
    p = container.add_paragraph()
    p.paragraph_format.space_before = Pt(space_before)
    p.paragraph_format.space_after = Pt(space_after)
    pPr = p._p.get_or_add_pPr()
    borders = OxmlElement("w:pBdr")
    bottom = OxmlElement("w:bottom")
    bottom.set(qn("w:val"), "single")
    bottom.set(qn("w:sz"), str(size))
    bottom.set(qn("w:space"), "1")
    bottom.set(qn("w:color"), color)
    borders.append(bottom)
    pPr.append(borders)
    return p


def shade(cell, hex_color):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), hex_color)
    tcPr.append(shd)


def table_borders(table, color="E3E8F0"):
    tbl = table._tbl
    tblPr = tbl.tblPr
    borders = OxmlElement("w:tblBorders")
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        el = OxmlElement(f"w:{edge}")
        el.set(qn("w:val"), "single")
        el.set(qn("w:sz"), "4")
        el.set(qn("w:space"), "0")
        el.set(qn("w:color"), color)
        borders.append(el)
    tblPr.append(borders)


def fix_table_layout(table, widths):
    """强制固定列宽 + 紧凑行距，避免转换器按内容撑高。"""
    table.autofit = False
    tblPr = table._tbl.tblPr
    layout = OxmlElement("w:tblLayout")
    layout.set(qn("w:type"), "fixed")
    tblPr.append(layout)
    for i, w in enumerate(widths):
        table.columns[i].width = w
    for row in table.rows:
        for i, cell in enumerate(row.cells):
            cell.width = widths[i]
            for p in cell.paragraphs:
                p.paragraph_format.line_spacing = 1.2
                p.paragraph_format.space_before = Pt(3)
                p.paragraph_format.space_after = Pt(3)


def add_page_number(section):
    footer = section.footer
    p = footer.paragraphs[0]
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    set_font(p.add_run("— "), size=9, color=LIGHT)
    run = p.add_run()
    set_font(run, size=9, color=LIGHT)
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = "PAGE"
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    run._r.append(begin)
    run._r.append(instr)
    run._r.append(end)
    set_font(p.add_run(" —"), size=9, color=LIGHT)


# ---------------------------------------------------------------- 文档骨架
doc = Document()

section = doc.sections[0]
section.page_width = Cm(21.0)
section.page_height = Cm(29.7)
section.top_margin = Cm(2.0)
section.bottom_margin = Cm(1.8)
section.left_margin = Cm(2.2)
section.right_margin = Cm(2.2)
section.different_first_page_header_footer = True

normal = doc.styles["Normal"]
normal.font.name = CN_FONT
normal.font.size = Pt(10.5)
normal.element.rPr.rFonts.set(qn("w:eastAsia"), CN_FONT)
normal.paragraph_format.line_spacing = 1.55

add_page_number(section)

# 页眉
header_p = section.header.paragraphs[0]
set_font(header_p.add_run("学生成绩管理系统  ·  界面设计预览"), size=8.5, color=LIGHT)
header_p.alignment = WD_ALIGN_PARAGRAPH.RIGHT

# ---------------------------------------------------------------- 封面
for _ in range(5):
    para(doc, "", after=0)

para(doc, "面向对象程序设计（C++）课程实践", size=11, color=BLUE, bold=True, after=10)
para(doc, "学生成绩管理系统", size=30, bold=True, after=4)
para(doc, "界面设计预览", size=19, color=GRAY, after=18)
rule(doc, color="2F6FED", size=12, space_before=2, space_after=22)

para(doc, "本文档汇总了界面层（B 部分）已完成的三套用户界面，"
          "包含登录窗口、学生端、教师端与管理员端，共计 9 个界面。"
          "所有图片均由程序以 --shot 模式真实渲染，非设计稿。",
     size=11, color=GRAY, after=26, line=1.75)

meta = doc.add_table(rows=4, cols=2)
meta.alignment = WD_TABLE_ALIGNMENT.LEFT
meta.autofit = False
rows = [
    ("项目分工", "数据层 A  ·  界面层 B  ·  业务层 C"),
    ("技术栈", "C++17  ·  Qt 6.12（Widgets）  ·  CSV 文件存储"),
    ("界面规模", "登录窗口 1 个 + 角色主界面 3 套 + 通用表单 1 类"),
    ("生成日期", "2026-11-30"),
]
for i, (k, v) in enumerate(rows):
    meta.columns[0].width = Cm(3.2)
    meta.columns[1].width = Cm(13.2)
    c0, c1 = meta.rows[i].cells
    c0.width = Cm(3.2)
    c1.width = Cm(13.2)
    p0 = c0.paragraphs[0]
    set_font(p0.add_run(k), size=9.5, color=LIGHT)
    p1 = c1.paragraphs[0]
    set_font(p1.add_run(v), size=9.5, color=INK)
    for c in (c0, c1):
        c.paragraphs[0].paragraph_format.space_after = Pt(4)

doc.add_page_break()

# ---------------------------------------------------------------- 设计总览
para(doc, "一 · 设计总览", size=17, bold=True, after=4)
rule(doc, space_after=14)

para(doc, "整套界面共用一份样式表，避免各页面各写一套配色。", size=10.5, color=GRAY, after=12)

tokens = [
    ("主色", "#2F6FED", "按钮、选中态、链接与标题强调色"),
    ("页面底色", "#EEF2F8", "窗口背景，衬托白色卡片"),
    ("卡片", "#FFFFFF + 10px 圆角 + 1px 边框", "承载信息的容器，统一内边距 18×16"),
    ("文字", "微软雅黑 13px", "标题 15–16px 加粗，辅助说明 12px 浅灰"),
    ("表格", "表头 #F7F9FC、斑马纹 #FAFBFE、行高 34px", "只读、整行选择、列宽自适应"),
    ("状态", "危险操作用 #C62828 红字描边", "删除、还原等不可撤销操作"),
]
tbl = doc.add_table(rows=len(tokens) + 1, cols=3)
table_borders(tbl)
widths = (Cm(2.6), Cm(6.4), Cm(7.6))
fix_table_layout(tbl, widths)
headers = ("元素", "取值", "用途")
for j, h in enumerate(headers):
    cell = tbl.rows[0].cells[j]
    shade(cell, "F7F9FC")
    p = cell.paragraphs[0]
    set_font(p.add_run(h), size=9.5, bold=True, color=RGBColor(0x5B, 0x65, 0x80))
for i, (a, b, c) in enumerate(tokens, start=1):
    for j, text in enumerate((a, b, c)):
        cell = tbl.rows[i].cells[j]
        p = cell.paragraphs[0]
        set_font(p.add_run(text), size=9, color=INK if j != 2 else GRAY)

para(doc, "", after=10)
para(doc, "布局原则", size=12.5, bold=True, after=6)
principles = [
    ("顶部固定信息栏", "始终显示系统名、角色徽章、当前用户与操作入口，任何页面都能一眼确认身份。"),
    ("卡片式分区", "信息、列表、操作各自成卡，功能分区清晰，避免整页堆控件。"),
    ("只读表格 + 按钮触发", "表格禁止直接编辑，所有修改走按钮与对话框，避免误触。"),
    ("反馈分层", "表单校验用内联红字，操作结果用弹窗，破坏性操作先二次确认。"),
]
for title, desc in principles:
    p = doc.add_paragraph(style="List Bullet")
    p.paragraph_format.space_after = Pt(6)
    p.paragraph_format.line_spacing = 1.5
    set_font(p.add_run(title + "："), size=10.5, bold=True)
    set_font(p.add_run(desc), size=10.5, color=GRAY)

doc.add_page_break()

# ---------------------------------------------------------------- 界面预览
SCREENS = [
    dict(
        title="1. 登录窗口",
        meta="对应文件 logindialog.cpp · 窗口尺寸 880 × 520",
        image="screenshots/01_login.png",
        desc="左侧品牌区用渐变承载系统定位与三类角色说明，右侧是克制的登录表单。"
             "校验失败时错误提示内联显示在输入框下方，不弹窗打断输入。",
        points=[
            "回车即可登录，「显示密码」可临时切换明文，适合教室演示环境。",
            "自动记住上次登录的账号，重复演示时不用反复输入。",
            "账号不存在、密码错误统一提示「账号或密码错误」，不泄露账号是否存在。",
            "被禁用的账号给出明确原因，提示联系管理员。",
        ],
    ),
    dict(
        title="2. 学生端主界面",
        meta="对应文件 studentpage.cpp · 角色：学生（只读）",
        image="screenshots/02_student.png",
        desc="学生端只有两类信息：我的备案信息与我的成绩。两张卡片纵向排列，"
             "信息卡内字段按三列两行铺开，成绩表占据剩余空间。",
        points=[
            "个人信息全部只读，页面右上角注明「由管理员备案，学生仅可查看」。",
            "成绩表按科目列出满分、成绩与状态，未录入的科目显示「未录入」而不是 0。",
            "底部实时汇总总分与平均分，排名与绩点标注为业务层接入项。",
            "刷新按钮只重新读取数据层，不重建页面，演示时响应更直接。",
        ],
    ),
    dict(
        title="3. 教师端主界面",
        meta="对应文件 teacherpage.cpp · 角色：教师（本班范围）",
        image="screenshots/03_teacher.png",
        desc="教务场景的核心页面。左右分栏（可拖动 3:2），左侧班级名单，右侧成绩详情，"
             "选中名单任意一行，右侧立即联动刷新。",
        points=[
            "模糊检索按学号或姓名实时过滤，并显示「匹配 2 / 6 人」。",
            "未选中学生时，右侧「录入 / 修改成绩」「编辑学生信息」自动置灰，避免空操作。",
            "底部集中放批量导入与两类导出，导入格式直接写在界面上。",
            "「排名与统计」入口已就位，等待业务层接入实现。",
        ],
    ),
    dict(
        title="4. 管理员端 · 账号管理",
        meta="对应文件 adminpage.cpp · 角色：超级管理员",
        image="screenshots/04_admin.png",
        desc="管理员端采用标签页结构，一屏一个职责。首页集中处理账号生命周期："
             "新增、重置密码、启用 / 禁用、修改角色、删除。",
        points=[
            "账号表显示用户名、角色、关联编号、状态与密码占位符，密码不直接暴露。",
            "删除当前登录账号会被拒绝；其余账号删除前二次确认。",
            "修改角色后提示「下次登录生效」，避免误解。",
            "密码列只显示占位符，避免在公共场合泄露他人密码。",
        ],
    ),
    dict(
        title="5. 管理员端 · 学生管理",
        meta="对应文件 adminpage.cpp · 学生档案维护",
        image="screenshots/04_admin_tab1.png",
        desc="全量学生档案的增删改。删除学生是破坏性操作，会同时清理其成绩与登录账号，"
             "因此在确认框里写清了影响范围。",
        points=[
            "新增与编辑复用同一个表单对话框，字段一致，减少理解成本。",
            "表格按学号、姓名、性别、年级、班级、联系方式六列展示。",
            "新增学生只建档案，账号需在「账号管理」中单独创建，页面有提示。",
            "学号重复会被数据层拒绝，界面直接给出提示，不会产生脏数据。",
        ],
    ),
    dict(
        title="6. 管理员端 · 班级与科目",
        meta="对应文件 adminpage.cpp · 基础数据维护",
        image="screenshots/04_admin_tab2.png",
        desc="班级与科目并排两张卡片，各自带独立的增删按钮，一屏之内即可看完所有基础数据。",
        points=[
            "班级下仍有学生时禁止删除，并提示具体人数，杜绝产生孤儿数据。",
            "删除科目会同时清理该科成绩，确认框明确说明。",
            "科目可设置满分，教师端录入成绩时上限随之调整。",
            "新增的班级或科目立即出现在各处下拉选项里，不需要重启程序。",
        ],
    ),
    dict(
        title="7. 管理员端 · 操作日志",
        meta="对应文件 adminpage.cpp · 数据来自 data/logs.csv",
        image="screenshots/04_admin_tab3.png",
        desc="按时间倒序展示登录与各类操作记录，最新一条在最上方。"
             "日志的采集规则与审计策略标注为业务层统一完善。",
        points=[
            "每条记录包含时间、操作者、操作内容三项，满足基本追溯需求。",
            "「刷新」即时从数据层重新读取，不做缓存。",
            "登录、注销、账号增删改、导入导出都会落一条记录。",
            "条目较多时表格内滚动，不会撑破页面布局。",
        ],
    ),
    dict(
        title="8. 管理员端 · 数据与备份",
        meta="对应文件 adminpage.cpp · 批量导入导出",
        image="screenshots/04_admin_tab4.png",
        desc="上方数据概览显示数据目录与各类对象数量，下方按「备份 / 导入 / 导出」三组排列操作按钮。",
        points=[
            "备份与还原复制整个 data 目录，还原前二次确认，防止误覆盖。",
            "导出 CSV 带 UTF-8 BOM，Excel 双击打开中文不乱码。",
            "导入文件格式直接写在页面上，学生与成绩两类格式一目了然。",
            "数据概览的计数随操作实时更新，可当作简单的自检手段。",
        ],
    ),
    dict(
        title="9. 通用表单对话框",
        meta="对应文件 uihelpers.cpp · FormDialog",
        image="screenshots/05_form.png",
        desc="所有新增、编辑类操作都复用同一个对话框类，只有字段类型不同："
             "文本、密码、数字、下拉四种，告别「一个操作一个对话框」。",
        points=[
            "数字字段自带范围与小数位约束，例如成绩限定 0–100，保留 1 位小数。",
            "底部可挂一行说明文字，用于提示覆盖规则、格式要求等。",
            "切换科目时，成绩输入框的上限会自动变成该科目的满分。",
            "「确定」为默认按钮，回车即可提交；「取消」不写入任何数据。",
        ],
        width=12.4,
        extra="fields",
    ),
]

para(doc, "二 · 界面预览", size=17, bold=True, after=4)
rule(doc, space_after=16)
para(doc, "以下 9 个界面按使用顺序排列：登录进入，再按角色展开。"
          "每张图下方列出该页面的关键设计处理。",
     size=10.5, color=GRAY, after=10)

for index, screen in enumerate(SCREENS):
    if index > 0:
        doc.add_page_break()

    para(doc, screen["title"], size=15, bold=True, after=2)
    para(doc, screen["meta"], size=8.5, color=LIGHT, after=10)

    para(doc, screen["desc"], size=10.5, color=GRAY, after=10, line=1.6)

    pic = doc.add_paragraph()
    pic.alignment = WD_ALIGN_PARAGRAPH.CENTER
    pic.paragraph_format.space_before = Pt(4)
    pic.paragraph_format.space_after = Pt(14)
    pic.add_run().add_picture(screen["image"], width=Cm(screen.get("width", PAGE_W)))

    para(doc, "设计要点", size=10.5, bold=True, after=4)
    for point in screen["points"]:
        p = doc.add_paragraph(style="List Bullet")
        p.paragraph_format.space_after = Pt(3)
        p.paragraph_format.line_spacing = 1.5
        set_font(p.add_run(point), size=9.5, color=INK)

    if screen.get("extra") == "fields":
        para(doc, "四类字段与控件的对应关系", size=10.5, bold=True, before=14, after=6)
        fields = [
            ("文本", "QLineEdit", "学号、姓名、班级名、联系方式"),
            ("密码", "QLineEdit（密码模式）", "初始密码、重置密码"),
            ("数字", "QDoubleSpinBox", "成绩、满分、学分，自带范围与小数位"),
            ("下拉", "QComboBox", "性别、角色、班级、科目"),
        ]
        ft = doc.add_table(rows=len(fields) + 1, cols=3)
        fw = (Cm(2.4), Cm(5.6), Cm(8.6))
        table_borders(ft)
        fix_table_layout(ft, fw)
        for j, h in enumerate(("字段类型", "对应控件", "典型用途")):
            cell = ft.rows[0].cells[j]
            shade(cell, "F7F9FC")
            set_font(cell.paragraphs[0].add_run(h), size=9, bold=True,
                     color=RGBColor(0x5B, 0x65, 0x80))
        for i, row in enumerate(fields, start=1):
            for j, text in enumerate(row):
                cell = ft.rows[i].cells[j]
                set_font(cell.paragraphs[0].add_run(text), size=9,
                         color=INK if j != 2 else GRAY)

# ---------------------------------------------------------------- 交互约定
doc.add_page_break()
para(doc, "三 · 交互与反馈约定", size=17, bold=True, after=4)
rule(doc, space_after=14)

para(doc, "同一类反馈在三种角色界面中保持一致，用户不必重新学习。", size=10.5,
     color=GRAY, after=12)

fb = [
    ("登录校验失败", "输入框下方红色内联提示", "不打断输入，光标自动回到出错字段"),
    ("表单字段不合法", "弹窗警告 + 保持对话框打开", "例如两次密码不一致、姓名为空"),
    ("操作成功", "弹窗提示结果", "例如「已保存：20250001 · 数学 = 92.0」"),
    ("破坏性操作", "二次确认框，按钮文案即动作", "删除、还原等，确认按钮写明「删除」「还原」"),
    ("不可用操作", "按钮置灰 + 悬停说明", "未选中学生时的成绩录入按钮"),
    ("列表为空", "表格留空并保留表头", "不弹出多余的提示框"),
]
tbl2 = doc.add_table(rows=len(fb) + 1, cols=3)
w2 = (Cm(3.2), Cm(5.9), Cm(7.5))
table_borders(tbl2)
fix_table_layout(tbl2, w2)
for j, h in enumerate(("场景", "反馈方式", "说明")):
    cell = tbl2.rows[0].cells[j]
    shade(cell, "F7F9FC")
    p = cell.paragraphs[0]
    set_font(p.add_run(h), size=9.5, bold=True, color=RGBColor(0x5B, 0x65, 0x80))
for i, row in enumerate(fb, start=1):
    for j, text in enumerate(row):
        cell = tbl2.rows[i].cells[j]
        p = cell.paragraphs[0]
        set_font(p.add_run(text), size=9, color=INK if j != 2 else GRAY)

para(doc, "", after=16)
para(doc, "说明", size=12.5, bold=True, after=6)
para(doc, "本预览对应仓库中界面层（B 部分）的当前实现，业务层（成绩校验、排名统计、"
          "图表、日志审计）尚未接入，相关入口以提示或注释标注。"
          "如需自行生成同样的截图，可运行：", size=10.5, color=GRAY, after=8)

code = doc.add_paragraph()
code.paragraph_format.left_indent = Cm(0.6)
code.paragraph_format.space_before = Pt(4)
code.paragraph_format.space_after = Pt(4)
set_font(code.add_run("Manage_system.exe --shot screenshots"), size=10, bold=True,
         color=BLUE, name="Consolas")

doc.save("界面设计预览.docx")
print("saved 界面设计预览.docx")
