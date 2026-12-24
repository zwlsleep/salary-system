"""按完整行向正式入口输入；每次运行使用独立档案目录。"""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parent.parent
EXECUTABLE = os.environ.get("SALARY_BIN", str(ROOT/"salary"))


class SalaryCli(unittest.TestCase):
    def setUp(self):
        self.hold = tempfile.TemporaryDirectory(prefix="salary-cli-", dir="/tmp")
        self.here = Path(self.hold.name)
        self.binary = self.here / "salary_cli_test"
        shutil.copy2(EXECUTABLE, self.binary)
        self.addCleanup(self.hold.cleanup)

    def has_archive(self):
        return any(self.here.glob("sal_*.dat"))

    def go(self,*lines):
        return self.go_raw(*lines)

    def go_raw(self,*lines):
        s="".join(str(x)+"\n" for x in lines).encode()
        proc=subprocess.run([str(self.binary)],cwd=self.hold.name,input=s,
                            capture_output=True,timeout=2)
        self.assertEqual(proc.returncode,0,proc.stdout.decode(errors="replace"))
        self.assertEqual(proc.stderr,b"")
        for name in ("salary", "task1b"):
            if (self.here / name).exists():
                raise AssertionError(f"新进程未能读取刚创建的档案：存在 {name}")
        return proc.stdout.decode()

    def open_month(self,month,*lines):
        y,m=divmod(month,100)
        n=len(list(self.here.glob("sal_*.dat")))
        return self.go("1",str(n+1),f"{y} {m:02d}",*lines)

    def run_month(self,month,*lines):
        return self.open_month(month,"0",*lines)

    def create(self,year,month,*lines):
        return self.open_month(year*100+month,*lines)

    def add(self,month,emp_id,name,dept,title,pay,remark="",yes="y"):
        return self.run_month(month,"2","1",emp_id,name,dept,title,pay,0,0,0,remark,yes)

    def test_menu_create_display_help(self):
        out=self.go("4","0")
        self.assertIn("使用说明",out)
        self.assertEqual(out.count("0. 退出"),2)
        out=self.create(2026,12,"0")
        self.assertIn("已新建",out)
        self.assertEqual(out.count("0. 退出"),2)
        self.assertIn("无记录",self.run_month(202612,"2","2","1","","0"))
        self.assertIn("已打开",self.create(2026,12,"0"))
        self.assertIn("请输入年份",self.go("1","2","2026 13","2026 12","0"))

    def test_add_search_changes_save(self):
        self.create(2026,12,"0")
        out=self.add(202612,100001,"张三","研发","工程师",10000,yes="n")
        self.assertIn("已取消",out)
        self.assertIn("无记录",self.run_month(202612,"2","2","1","","0"))
        out=self.add(202612,100001,"张三","研发","工程师",10000)
        self.assertIn("7667.50",out)
        self.assertIn("新增完成",out)
        self.assertIn("编号已存在",self.add(202612,100001,"王","销售","职员",2000))
        out=self.run_month(202612,"2","4",100001,"李明","销售","","12000",100,0,500,"备注","y")
        self.assertIn("已修改",out)
        self.assertIn("100001",self.run_month(202612,"2","3","1",100001,"","0"))
        self.assertIn("销售",self.run_month(202612,"2","3","5","销售","","0"))
        self.assertIn("共找到 1 条",self.run_month(202612,"2","3","7","备注","","0"))
        self.assertIn("100001",self.run_month(202612,"2","2","1","","0"))
        out=self.run_month(202612,"2","4",100001,"","","","","","","","修订","y")
        self.assertIn("已修改",out)
        self.assertIn("共找到 1 条",self.run_month(202612,"2","3","7","修订","","0"))

    def test_delete_restore_visibility_and_paging(self):
        self.create(2026,12,"0")
        self.add(202612,100001,"甲","研发","员工",6000)
        self.add(202612,100002,"乙","销售","员工",9000)
        self.assertIn("已逻辑删除",self.run_month(202612,"2","5",100001,"y"))
        self.assertIn("已删",self.run_month(202612,"2","2","2"))
        self.assertIn("已恢复",self.run_month(202612,"2","5",100001,"1","y"))
        self.assertIn("有效",self.run_month(202612,"2","2","1","","0"))
        self.add(202612,100003,"丙","研发","员工",3000)
        out=self.run_month(202612,"2","5",100002,"y","","5",100002,"2","y","","0","0")
        self.assertIn("已永久删除",out)
        self.assertIn("未找到",self.run_month(202612,"2","5",100002))
        self.assertIn("总扣除",self.run_month(202612,"3","4"))
        self.assertIn("100003",self.run_month(202612,"3","5","1","2","","0","2","2","1","","0"))

    def test_two_months_and_report(self):
        self.create(2025,12,"0")
        self.add(202512,100001,"早期","研发","员工",6000)
        self.assertIn("已新建",self.create(2026,1,"0"))
        self.assertIn("已打开",self.open_month(202512,"0"))
        self.assertIn("6000",self.run_month(202512,"2","5",100001,"y","n"))
        out=self.run_month(202512,"1","0","3","1","","0")
        self.assertIn("汇总报表",out)
        out=self.run_month(202512,"1","0","2","0","0")
        self.assertIn("选择对比月份",out)

    def test_direct_open_or_create_at_operation_entry(self):
        out=self.go("2","1","1","2026 12",100001,"张三","研发","工程师",10000,0,0,0,"","y","","0","0")
        self.assertIn("新建月份",out)
        self.assertNotIn("读取其他年月",out)
        self.assertIn("已新建并打开空档案 sal_202612.dat",out)
        self.assertIn("新增完成",out)
        self.assertTrue((self.here/"sal_202612.dat").exists())

    def test_employee_menu_has_no_open_month_option(self):
        out=self.go("2","0","0")
        self.assertIn("5. 删除记录",out)
        self.assertNotIn("6. 打开或新建月份",out)
        self.assertNotIn("sal_202604.dat",out)

    def test_zero_cancel_returns_without_pause(self):
        out=self.go("2","1","0","0","0")
        self.assertIn("暂未检测到已有档案月份",out)
        self.assertNotIn("按回车继续",out)
        out=self.go("2","1","1","2026 05","0","0","0")
        self.assertIn("已新建并打开空档案 sal_202605.dat",out)
        self.assertNotIn("按回车继续",out)
        out=self.go("1","1","2","0","0","0")
        self.assertIn("选择对比月份",out)
        self.assertIn("暂未检测到其他已有档案月份",out)
        self.assertNotIn("按回车继续",out)

    def test_pause_prompt_without_zero_return(self):
        self.create(2026,12,"0")
        self.add(202612,100001,"张三","研发","工程师",10000)
        out=self.run_month(202612,"3","3","0","0","0")
        self.assertIn("按回车继续...",out)
        self.assertNotIn("输入 0 返回",out)
        self.assertNotIn("按0返回",out)
        self.assertIn("应发分段统计",out)
        self.assertIn("┌",out)
        after=out[out.index("按回车继续"):]
        self.assertIn("统计汇总",after)
        self.assertIn("企业员工薪资管理系统",after)

    def test_generic_tables_paginate_and_navigate(self):
        self.create(2026,12,"0")
        for i in range(12):
            self.add(202612,100001+i,"职工%d"%i,"部门%d"%i,"工程师",6000+i*100)
        out=self.run_month(202612,"3","1","n","p","q","0","0")
        self.assertIn("部门统计",out)
        self.assertIn("第 1 / 2 页，共 12 条记录",out)
        self.assertIn("第 2 / 2 页，共 12 条记录",out)
        self.assertEqual(out.count("第 1 / 2 页，共 12 条记录"),2)
        out=self.run_month(202612,"1","0","3","1","n","p","q","0")
        self.assertIn("汇总报表",out)
        self.assertIn("第 1 / 2 页，共 12 条记录",out)
        self.assertIn("第 2 / 2 页，共 12 条记录",out)
        for m in range(1,12):
            self.create(2026,m,"0")
        out=self.go_raw("1","0","1","n","p","q","0","0")
        self.assertIn("所有月份数据",out)
        self.assertIn("第 1 / 2 页，共 12 条记录",out)
        self.assertIn("第 2 / 2 页，共 12 条记录",out)

    def test_table_pagination_next_prev_and_return(self):
        self.create(2026,12,"0")
        for i in range(12):
            self.add(202612,100001+i,"职工%d"%i,"研发","工程师",6000+i*100)
        out=self.run_month(202612,"2","2","1","q","0")
        self.assertIn("第 1 / 2 页，共 12 条记录",out)
        self.assertIn("n-下一页  p-上一页  按0返回",out)
        out=self.run_month(202612,"2","2","1","n","p","q","0")
        self.assertIn("第 2 / 2 页，共 12 条记录",out)
        self.assertEqual(out.count("第 1 / 2 页，共 12 条记录"),2)
        self.assertIn("100001",out)
        self.assertIn("100012",out)
        out=self.run_month(202612,"2","3","5","研发","n","q","0")
        self.assertIn("共找到 12 条",out)
        self.assertIn("第 1 / 2 页，共 12 条记录",out)
        self.assertIn("第 2 / 2 页，共 12 条记录",out)

    def test_direct_compare_and_report_without_preopen(self):
        out=self.go("1","0","2","1","2026 01","1","2025 12","","0","0")
        self.assertIn("新建月份",out)
        self.assertIn("已新建并打开空档案 sal_202601.dat",out)
        self.assertIn("请选择要对比的月份",out)
        self.assertIn("本月 202601 对比历史 202512",out)
        self.assertTrue((self.here/"sal_202512.dat").exists())

    def test_compare_picker_excludes_current_month(self):
        self.create(2025,12,"0")
        self.add(202512,100001,"早期","研发","员工",6000)
        self.create(2026,1,"0")
        self.add(202601,100002,"后期","销售","员工",8000)
        out=self.go_raw("1","2","2","1","0","0","0")
        self.assertIn("选择对比月份",out)
        picker=out[out.index("选择对比月份"):]
        self.assertIn("2025 年 12 月",picker)
        self.assertNotIn("2026 年 01 月",picker)
        self.assertIn("本月 202601 对比历史 202512",out)

    def test_compare_rejects_current_month_typed(self):
        self.create(2025,12,"0")
        self.add(202512,100001,"早期","研发","员工",6000)
        self.create(2026,1,"0")
        self.add(202601,100002,"后期","销售","员工",8000)
        out=self.go_raw("1","2","2","2","2026 01","2025 12","0","0","0")
        self.assertIn("不能选择当前月份",out)
        self.assertIn("本月 202601 对比历史 202512",out)

    def test_direct_report_without_preopen(self):
        out=self.go("1","0","3","1","1","2026 03","","0","0","0")
        self.assertIn("已新建并打开空档案 sal_202603.dat",out)
        self.assertIn("汇总报表",out)
        self.assertTrue((self.here/"sal_202603.dat").exists())

    def test_monthly_read_history_and_list_all_months(self):
        self.create(2025,12,"0")
        self.add(202512,100001,"早期","研发","员工",6000)
        self.create(2026,1,"0")
        self.add(202601,100002,"后期","销售","员工",8000)
        out=self.go_raw("1","1","0","0")
        self.assertNotIn("检测到已有档案月份",out)
        self.assertIn("2025 年 12 月",out)
        self.assertIn("2026 年 01 月",out)
        self.assertIn("已打开 2025 年 12 月，有效记录 1",out)
        out=self.go_raw("1","0","1","","0","0")
        self.assertIn("所有月份数据",out)
        self.assertIn("2025-12",out)
        self.assertIn("2026-01",out)
        self.assertIn("6000.00",out)
        self.assertIn("8000.00",out)

    def test_no_startup_month_picker_and_dirty_exit(self):
        out=self.create(2025,12,"0")
        self.assertNotIn("存在未保存的更改",out)
        self.add(202512,100001,"早期","研发","员工",6000)
        out=self.create(2026,1,"0")
        self.assertNotIn("切换会放弃",out)
        self.assertNotIn("存在未保存的更改",out)
        out=self.go("0")
        self.assertNotIn("检测到已有档案月份",out)
        self.assertNotIn("请选择要打开的月份",out)
        self.assertIn("企业员工薪资管理系统",out)
        out=self.go("1","3","2026 03","0")
        self.assertIn("该月份不存在，已新建并打开空档案 sal_202603.dat",out)

    def test_statistics_only_opens_existing_history_month(self):
        self.create(2025,12,"0")
        self.add(202512,100001,"早期","研发","员工",6000)
        out=self.go_raw("3","1","0","0")
        self.assertIn("选择月份",out)
        self.assertIn("2025 年 12 月",out)
        self.assertNotIn("读取其他年月",out)
        self.assertNotIn("新建月份",out)
        self.assertIn("统计汇总",out)
        self.assertIn("2. 员工统计",out)

    def test_statistics_without_archive_does_not_create_month(self):
        out=self.go_raw("3","","0")
        self.assertIn("暂无历史月份档案",out)
        self.assertFalse(list(self.here.glob("sal_*.dat")))

    def test_archives_found_in_executable_folder_when_cwd_empty(self):
        self.create(2026,12,"0")
        self.add(202612,100001,"张三","研发","工程师",10000)
        with tempfile.TemporaryDirectory(prefix="salary-empty-cwd-", dir="/tmp") as other:
            s="1\n1\n0\n0\n".encode()
            proc=subprocess.run([str(self.binary)],cwd=other,input=s,
                                capture_output=True,timeout=2)
            self.assertEqual(proc.returncode,0,proc.stdout.decode(errors="replace"))
            out=proc.stdout.decode()
            self.assertIn("2026 年 12 月",out)
            self.assertIn("已打开 2026 年 12 月，有效记录 1",out)
            self.assertEqual(list(Path(other).glob("sal_*.dat")),[])

    def test_archive_keys_are_encoding_independent(self):
        self.create(2026,12,"0")
        self.add(202612,100001,"张三","研发","工程师",10000)
        archive=self.here/"sal_202612.dat"
        lines=archive.read_text(encoding="utf-8").splitlines()
        rewritten=[]
        for line in lines:
            if "=" in line:
                key=line.split("=",1)[0]
                if key not in ("total",):
                    line="KEY="+line.split("=",1)[1]
            rewritten.append(line)
        archive.write_text("\n".join(rewritten)+"\n",encoding="utf-8")
        out=self.go("1","1","0","0")
        self.assertIn("已打开 2026 年 12 月，有效记录 1",out)


if __name__=="__main__":
    unittest.main(verbosity=2)
