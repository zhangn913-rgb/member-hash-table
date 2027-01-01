"""Exercise the Windows console program using isolated, disposable data."""

from pathlib import Path
import subprocess
import tempfile
import unittest


EXE = Path(__file__).resolve().parents[1] / "x64" / "Release" / "MemberHashTable.exe"


class MemberSystemTests(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = Path(folder.name)

    def menu(self, *keys):
        entries = "\n".join(map(str, keys)) + "\n"
        result = subprocess.run(
            [str(EXE)],
            cwd=self.work,
            input=entries.encode("gbk"),
            capture_output=True,
            timeout=10,
            check=True,
        )
        # A Windows username in the data path may use another code page.
        return result.stdout.decode("gbk", errors="replace")

    def test_initial_lookup_and_duplicate(self):
        output = self.menu(2, "abc", "M1023", 1, 1001, 11, 9, 0)
        self.assertIn("编号应为正整数", output)
        self.assertIn("[0] -> [1] -> [4] -> [9]", output)
        self.assertIn("会员姓名：张伟", output)
        self.assertIn("编号 M1001 已存在", output)
        self.assertIn("M1023 -> M1012 -> M1001 -> NULL", output)
        self.assertRegex(output, r"成功\s+4\s+2\.25\s+2\.25\s+1\.75\s+2\.50")

    def replace_member(self):
        return self.menu(
            4, 1002, 1, 2, 1023,
            1, 1034, "刘洋", "123", "00000000007", "郑州", "白银",
            3, 1034, 4, "黄金", 9, 0,
        )

    def test_deleted_slot_and_reload(self):
        output = self.replace_member()
        self.assertIn("[1]已删 -> [4] -> [9]", output)
        self.assertIn("开放表探测 4 次    编号比较：开放表 3", output)
        self.assertIn("手机号格式不正确", output)
        self.assertIn("自动识别姓名首字母：L", output)
        self.assertIn("新增成功。M1034 刘洋，开放表下标 1，链地址桶 0", output)
        self.assertRegex(output, r"成功\s+4\s+2\.50\s+2\.50\s+2\.50\s+2\.50")
        self.assertTrue((self.work / "members.txt").is_file())
        reloaded = self.menu(2, 1034, 2, 1002, 11, 0)
        self.assertIn("加载成功，共 4 名会员", reloaded)
        self.assertIn("会员等级：黄金", reloaded)
        self.assertIn("未找到会员 M1002", reloaded)
        self.assertIn("M1034 -> M1023 -> M1012 -> M1001 -> NULL", reloaded)

    def test_probe_limit_rolls_back_chain_insert(self):
        self.replace_member()
        output = self.menu(
            1, 1045, "李新", "00000000008", "郑州", "黄金",
            1, 1056, "王新", "00000000009", "南京", "黄金",
            1, 1067, "赵新", "00000000010", "北京", "普通",
            2, 1067, 0,
        )
        self.assertIn("两张表均未新增该会员", output)
        self.assertIn("[0] -> [1] -> [4] -> [9] -> [5] -> [3]", output)
        self.assertIn("未找到会员 M1067", output)
        reloaded = self.menu(2, 1067, 11, 0)
        self.assertIn("加载成功，共 6 名会员", reloaded)
        self.assertIn("未找到会员 M1067", reloaded)
        self.assertIn("M1056 -> M1045 -> M1034 -> M1023 -> M1012 -> M1001 -> NULL", reloaded)


if __name__ == "__main__":
    unittest.main(verbosity=2)
