#include "salary.h"
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#endif

/* ==================== 程序入口与 Windows 控制台编码配置 ==================== */

#if defined(_WIN32)
static void configure_console(void)
{
#if !defined(_MSC_VER) || _MSC_VER >= 1900
    const unsigned char *probe = (const unsigned char *)"企业";
    if (probe[0] == 0xE4 && probe[1] == 0xBC) {
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
    } else {
        SetConsoleOutputCP(936);
        SetConsoleCP(936);
    }
#endif
}
#else
static void configure_console(void)
{
}
#endif

int main(void)
{
    Input state;
    configure_console();
    for (;;) {
        state = menu();
        if (state.end_of_input) {
            if (cur_month > 0 && dirty && signed_out_with_changes()) break;
            if (feof(stdin)) break;
            clearerr(stdin);
        } else if (state.signed_out) {
            if (cur_month > 0 && dirty && !signed_out_with_changes()) continue;
            break;
        }
    }
    free_list(head);
    head = tail = NULL;
    count = cur_month = 0;
    dirty = 0;
    return 0;
}


/* ==================== 主菜单与职工管理菜单 ==================== */

static Input employee_manage(void)
{
    for (;;) {
        int choice;
        Input result;
        char title[64];
        static const char *rows[] = {
            " 1. 录入职工", " 2. 显示列表", " 3. 查询记录",
            " 4. 修改记录", " 5. 删除记录", " 6. 打开或新建月份",
            " 0. 返回"
        };
        clrscr();
        if (cur_month > 0)
            snprintf(title, sizeof title, "职工管理（当前 %04d%02d）",
                     cur_month / 100, cur_month % 100);
        else snprintf(title, sizeof title, "职工管理");
        printf("\n");
        choice = ui_menu_select(title, 44, rows, 7, "请选择：");
        if (choice < 0) return (Input){1, 0, 0};
        if (choice == 0) return (Input){0, 0, 0};
        if (choice == 6) {
            int st = choose_month();
            if (st == 1) return (Input){0, 0, 1};
            if (st < 0) continue;
            menu_pause();
            continue;
        }
        switch (choice) {
        case 1: result = add_record(); break;
        case 2: result = display(); break;
        case 3: result = find(); break;
        case 4: result = modify(); break;
        default: result = del_record(); break;
        }
        if (result.end_of_input || result.signed_out) return result;
        if (result.input_error) continue;
        if (choice != 2 && choice != 3) menu_pause();
    }
}

Input handle_choice(int choice)
{
    switch (choice) {
    case 1: return month_manage();
    case 2: return employee_manage();
    case 3: return statistics();
    case 4: return help();
    case 0: return (Input){0, 0, 1};
    default: printf("\n请输入 0～4。\n"); return (Input){0, 0, 0};
    }
}

Input menu(void)
{
    static const char *rows[] = {
        " 1. 月度档案", " 2. 职工管理", " 3. 统计汇总",
        " 4. 帮助", " 0. 退出"
    };
    char title[64];
    int choice;
    clrscr();
    if (cur_month > 0)
        snprintf(title, sizeof title, "企业员工薪资管理系统（%04d%02d）",
                 cur_month / 100, cur_month % 100);
    else snprintf(title, sizeof title, "企业员工薪资管理系统");
    printf("\n");
    choice = ui_menu_select(title, 44, rows, 5, "请选择：");
    if (choice < 0) return (Input){1, 0, 0};
    return handle_choice(choice);
}


/* ==================== 使用说明 ==================== */

Input help(void)
{
    clrscr();
    printf("\n");
    ui_box_header(stdout, "使用说明", 78);
    ui_box_row(stdout, "1. 先打开或新建月份，档案名 sal_YYYYMM.dat；切换或退出时提示未保存修改。", 78);
    ui_box_row(stdout, "2. 编号为六位数字，金额非负；录入和修改确认后自动重算并保存。", 78);
    ui_box_row(stdout, "3. 列表与查询结果每页显示 10 条：n-下一页，p-上一页，按0返回。", 78);
    ui_box_row(stdout, "4. 删除分逻辑删除与永久删除；逻辑删除记录可在「删除记录」中恢复。", 78);
    ui_box_row(stdout, "5. 统计只含有效记录。养老8%、医疗2%、失业0.5%、公积金12%", 78);
    ui_box_row(stdout, "   按基本工资乘比例并受缴费基数上下限约束；个税按年度累计预扣法计算。", 78);
    ui_box_row(stdout, "6. 部门统计、应发分段、扣除合计和工资排序结果均保存在当月档案中。", 78);
    ui_box_row(stdout, "7. 汇总报表和工资条可输出到指定 UTF-8 文本文件，同名文件会被覆盖。", 78);
    ui_box_row(stdout, "8. 编译：在本目录执行 make，运行 ./salary；需要 C11 编译器与浮点库。", 78);
    ui_box_row(stdout, "9. 菜单支持上下键选择、回车确认，也可直接输入数字选项。", 78);
    ui_box_end(stdout, 78);
    menu_pause();
    return (Input){0, 0, 0};
}


/*
 * 单独编译 main.c（如 IDE 直接“运行当前文件”）时自动并入其余模块；
 * Makefile 与 build 脚本分离编译全部 .c 时定义 SALARY_SEPARATE 跳过此块。
 */
#ifndef SALARY_SEPARATE
#include "calc.c"
#include "storage.c"
#include "employee.c"
#include "month.c"
#include "report.c"
#include "ui.c"
#include "menu.c"
#endif

