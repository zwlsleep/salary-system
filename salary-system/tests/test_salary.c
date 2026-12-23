#include "../salary.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int failures;

static void check(int ok, const char *name)
{
    printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) ++failures;
}

static void near(double actual, double expected)
{
    check(fabs(actual - expected) < 0.00001, "金额断言");
}

static void seed(Node *p, long id, const char *name, const char *dept, double basic, double bonus)
{
    memset(p, 0, sizeof *p);
    p->emp_id = id;
    snprintf(p->name, sizeof p->name, "%s", name);
    snprintf(p->dept, sizeof p->dept, "%s", dept);
    snprintf(p->title, sizeof p->title, "技术员");
    p->base_pay = basic;
    p->bonus = bonus;
    calc_salary(p);
}

static int list_ok(void)
{
    Node *p = head, *prev = NULL;
    long n = 0;
    while (p != NULL) {
        if (p->prev != prev) return 0;
        prev = p;
        p = p->next;
        ++n;
    }
    return tail == prev && n == get_count() && n == count;
}

static void test_calc(void)
{
    static const double cases[][2] = {
        {0,0}, {3000,90}, {3000.001,90}, {3000.01,90}, {12000,990}, {12000.004,990}, {12000.01,990},
        {25000,3590}, {25000.004,3590}, {25000.01,3590}, {35000,6090}, {35000.004,6090}, {35000.01,6090},
        {55000,12090}, {55000.004,12090}, {55000.01,12090}, {80000,20840}, {80000.004,20840}, {80000.01,20840},
        {3000.005,90.00}, {2999.995,90.00}, {11999.995,990.00}, {12000.005,990.00}, {120000,38840.00},
        {1000,30}, {2500,75}, {20000,2590}, {30000,4840}, {45000,9090},
        {70000,17340}, {100000,29840}
    };
    size_t i;
    Node p;
    for (i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        if (fabs(calc_tax(cases[i][0]) - cases[i][1]) >= 0.00001) printf("tax mismatch %f %f\n", cases[i][0], calc_tax(cases[i][0]));
        near(calc_tax(cases[i][0]), cases[i][1]);
    }
    calc_tax(NAN);
    check(calc_tax(-1.0) == 0.0 && calc_tax(NAN) == 0.0, "负应税所得及非数字不失真");
    seed(&p, 123456, "甲", "研发", 10000.01, 500.03);
    p.post_allow = 1200.02;
    calc_salary(&p);
    near(p.gross, 11700.06);
    near(p.house_fund, 1200.00);
    near(p.pension, 800.00);
    near(p.medical, 200.00);
    near(p.unemp, 50.00);
    near(p.tax, 235.01);
    near(p.total_deduct, 2485.01);
    near(p.net, 9215.05);
}

static void test_chain(void)
{
    Node *p;
    int i;
    long used[24];
    set_list();
    cur_month = 0;
    for (i = 0; i < 24; ++i) {
        p = calloc(1, sizeof *p);
        if (p == NULL) abort();
        used[i] = 100100 + i * 3;
        seed(p, used[i], i % 2 ? "王" : "李", i % 3 ? "研发" : "销售", i < 2 ? 1000.0 : 1000.0 + i * 500.0, 0.0);
        check(append_node(p) == 1, "插入尾节点");
        check(find_by_id(head, p->emp_id) == p, "精确查找");
    }
    check(list_ok(), "全部插入后双向链表一致");
    p = calloc(1, sizeof *p);
    seed(p, used[3], "重复", "研发", 1.0, 0.0);
    check(append_node(p) == 0, "编号查重失败即回退");
    free(p);
    p = head;
    while (p != NULL) {
        if (p->emp_id >= 100127) p->deleted = 1;
        p = p->next;
    }
    sort_nodes(5, 0);
    check(list_ok() && head->emp_id == 100100 && tail->emp_id == 100169 && head->deleted == 0, "升序且不改变逻辑删除标记");
    sort_nodes(5, 1);
    check(head != NULL && head->emp_id == 100124 && head->next != NULL
          && head->next->deleted == 0 && head->net >= head->next->net, "有效工资降序");
    check(list_ok(), "降序两向链接完整");
    sort_nodes(4, 1);
    check(list_ok() && head->emp_id == 100124 && head->next != NULL
          && head->next->deleted == 0 && head->gross >= head->next->gross, "已删记录始终置后且高薪在前");
    sort_nodes(1, 0);
    check(list_ok() && head->emp_id == 100100 && head->deleted == 0, "编号升序");
    sort_nodes(2, 1);
    check(list_ok(), "姓名及部门排序");
    remove_node(find_by_id(head, 100100));
    check(head != NULL && head->prev == NULL && list_ok(), "摘出首节点");
    remove_node(find_by_id(head, 100126));
    check(list_ok() && tail->next == NULL, "摘出尾节点");
    while (head != NULL) remove_node(head);
    check(head == NULL && tail == NULL && count == 0 && remove_node(NULL) == NULL, "链表可清空并安全释放");
}

static void test_interactive_core(void)
{
    FILE *transcript;
    int saved_out = dup(STDOUT_FILENO);
    int saved_in = dup(STDIN_FILENO);
    if (saved_out < 0 || saved_in < 0) abort();
    if (!freopen("/tmp/salary-core-stdout.txt", "w", stdout)) abort();
    transcript = fopen("/tmp/salary-core-stdin.txt", "w");
    if (transcript == NULL) abort();
    fputs("100001\n张三\n研发\n工程师\n10000\n0\n0\n0\n\ny\n", transcript);
    fputs("100000\n测试\n销售\n职员\n1000\n0\n0\n0\n\ny\n", transcript);
    fputs("100001\n", transcript);
    fputs("100001\n\n\n\n15000\n\n\n\n\ny\n", transcript);
    fputs("100001\ny\n", transcript);
    fputs("100001\n1\ny\n", transcript);
    fputs("100001\ny\n", transcript);
    fputs("100001\n2\ny\n", transcript);
    fputs("100001\n", transcript);
    fputs("1\n\n0\n", transcript);
    fputs("1\n100000\n\n0\n", transcript);
    fputs("4\n测试\n\n0\n", transcript);
    fputs("1\n\n0\n", transcript);
    fputs("2\n\n0\n", transcript);
    fputs("3\n\n0\n", transcript);
    fputs("4\n2\n", transcript);
    fputs("0\n4\n\n0\n", transcript);
    fputs("100000\ny\n", transcript);
    fclose(transcript);
    if (freopen("/tmp/salary-core-stdin.txt", "r", stdin) == NULL) abort();
    set_list();
    cur_month = 299912;
    save_current();
    check(head == NULL && cur_month == 299912, "新建空档案含正确月份");
    add_record();
    add_record();
    add_record();
    check(get_count() == 2 && exist(100001) && exist(100000), "录入及查重");
    modify();
    check(find_by_id(head, 100001)->base_pay == 15000.0 && list_ok(), "修改重算及链接");
    del_record();
    check(!exist(100001) && count == 2, "逻辑删除保留节点");
    del_record();
    check(exist(100001), "恢复记录");
    del_record();
    del_record();
    check(find_by_id(head, 100001) == NULL && tail->emp_id == 100000 && count == 1, "永久删除首节点");
    del_record();
    display();
    find();
    find();
    statistics();
    statistics();
    statistics();
    sort();
    check(head->emp_id == 100000 && count == 1 && list_ok(), "各核心业务和双页查询可用");
    month_manage();
    del_record();
    open_period(299912);
    check(count == 1 && head->deleted == 1, "再次读档保留逻辑删除标记");
    save_current();
    while (head != NULL) remove_node(head);
    print_reports("/tmp/salary-core-report.txt", 0);
    print_report();
    free_list(head);
    head = tail = NULL;
    fflush(stdout);
    clearerr(stdin);
    dup2(saved_in, STDIN_FILENO);
    dup2(saved_out, STDOUT_FILENO);
    close(saved_in);
    close(saved_out);
    clearerr(stdout);
    remove("/tmp/salary-core-report.txt");
}

int main(void)
{
    test_calc();
    test_chain();
    test_interactive_core();
    if (failures) {
        printf("%d FAILURES\n", failures);
        return 1;
    }
    puts("UNIT TESTS OK");
    return 0;
}
