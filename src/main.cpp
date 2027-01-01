#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <locale.h>
#include <windows.h>
#include <conio.h>
#include <wchar.h>

#define TABLE_SIZE 11
#define MEMBER_FILE "members.txt"

// 会员档案
typedef struct
{
    int id;          // 会员编号
    char name[50];   // 姓名
    char phone[20];  // 手机号
    char city[50];   // 城市
    char level[20];  // 会员等级
    char initial;    // 姓名拼音首字母
} Member;

// 定义单链表结点
typedef struct Node
{
    Member data;
    struct Node* next;
} Node;

// 每个位置只处于下面三种状态之一
typedef enum
{
    EMPTY = 0,  // 从未使用
    USED,       // 已存入会员
    DELETED     // 会员已删除
} Status;

// 定义哈希表中的一个存储位置
typedef struct
{
    Member data;
    Status state;
} HashSlot;

// 会员管理系统
typedef struct
{
    HashSlot table[TABLE_SIZE];
    Node* buckets[TABLE_SIZE];
    int dirty;       // 插入、修改、删除成功后置 1，保存成功后置 0
} MemberSystem;

// 哈希函数：除留余数法
int hashFunction(int id)
{
    return id % TABLE_SIZE;
}

// 二次探测插入。成功返回下标，失败返回负数。
// -1 表示探测路径上没有空位，-2 表示编号重复，-3 表示编号非法。
int insertMember(HashSlot table[], const Member* p)
{
    // 检查编号是否合法
    if (p->id <= 0)
    {
        return -3;
    }

    int index = hashFunction(p->id);
    int target = -1;

    for (int i = 0; i <= TABLE_SIZE / 2; i++)
    {
        int pos = (index + i * i) % TABLE_SIZE;

        if (table[pos].state == USED)
        {
            if (table[pos].data.id == p->id)
            {
                return -2;
            }

            continue;
        }

        // 记下第一个可用位置，遇到 DELETED 仍要向后查重
        if (target == -1)
        {
            target = pos;
        }

        // 遇到从未使用的位置，结束查重
        if (table[pos].state == EMPTY)
        {
            break;
        }
    }

    // 没有找到可插入的位置
    if (target == -1)
    {
        return -1;
    }

    table[target].data = *p;
    table[target].state = USED;
    return target;
}

// 记录一次真实查找。开放表保存访问的下标，链表保存经过的编号。
typedef struct
{
    int path[TABLE_SIZE];
    int visits;
    int comparisons;
} SearchTrace;

// 查找时沿用插入的探测顺序，找到返回下标，未找到返回 -1
int findOpenTraced(const HashSlot table[], int id, SearchTrace* trace)
{
    if (trace) *trace = {};
    // 检查会员编号是否合法
    if (id <= 0)
    {
        return -1;
    }

    int index = hashFunction(id);

    for (int i = 0; i <= TABLE_SIZE / 2; i++)
    {
        int pos = (index + i * i) % TABLE_SIZE;

        if (trace)
        {
            trace->path[trace->visits++] = pos;
            if (table[pos].state == USED) trace->comparisons++;
        }

        // 遇到 EMPTY 可判定未找到，遇到 DELETED 要继续探测
        if (table[pos].state == EMPTY)
        {
            return -1;
        }

        if (table[pos].state == USED &&
            table[pos].data.id == id)
        {
            return pos;
        }
    }

    return -1;
}

int findMember(const HashSlot table[], int id)
{
    return findOpenTraced(table, id, NULL);
}

// 删除指定编号的会员
int deleteMember(HashSlot table[], int id)
{
    int pos = findMember(table, id);

    if (pos < 0)
    {
        return 0;
    }

    // 保留探测路径，让后续会员仍然能被查到
    table[pos].state = DELETED;
    return 1;
}

// 按原编号更新会员资料
int updateMember(HashSlot table[], const Member* p)
{
    int pos = findMember(table, p->id);

    if (pos < 0)
    {
        return 0;
    }

    table[pos].data = *p;
    return 1;
}

// 只在交互控制台使用颜色，重定向时仍输出纯文本。
static HANDLE consoleOut;
static WORD normalColor;
static UINT oldInputCP, oldOutputCP;
static int interactive;

void restoreConsole(void)
{
    fflush(stdout);
    SetConsoleTextAttribute(consoleOut, normalColor);
    SetConsoleOutputCP(oldOutputCP);
    if (interactive) SetConsoleCP(oldInputCP);
}

void initConsole(void)
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    consoleOut = GetStdHandle(STD_OUTPUT_HANDLE);
    if (!GetConsoleScreenBufferInfo(consoleOut, &info))
    {
        consoleOut = NULL;
        return;
    }
    normalColor = info.wAttributes;
    oldOutputCP = GetConsoleOutputCP();
    oldInputCP = GetConsoleCP();
    DWORD mode;
    interactive = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) != 0;
    // 本项目按简体中文 Windows 的代码页编译，退出时恢复原终端设置。
    SetConsoleOutputCP(936);
    if (interactive) SetConsoleCP(936);
    atexit(restoreConsole);
}

enum { CYAN = 11, GREEN = 10, GOLD = 14, PURPLE = 13, WHITE_TEXT = 15 };

void color(int foreground = 0)
{
    if (!consoleOut) return;
    WORD attr = normalColor;
    if (foreground)
    {
        // 浅色背景使用较深的字色。
        int bg = (normalColor >> 4) & 15;
        if (bg == 7 || bg >= 8) foreground &= 7;
        if (foreground == bg) foreground = normalColor & 15;
        attr = (WORD)((normalColor & 0xfff0) | foreground);
    }
    fflush(stdout);
    SetConsoleTextAttribute(consoleOut, attr);
}

void levelColor(const char* level)
{
    if (strcmp(level, "黄金") == 0) color(GOLD);
    else if (strcmp(level, "钻石") == 0) color(CYAN);
    else if (strcmp(level, "白金") == 0) color(PURPLE);
    else if (strcmp(level, "白银") == 0) color(WHITE_TEXT);
    else color(GREEN);
}

void title(const char* text)
{
    color(CYAN);
    printf("\n  %s\n", text);
    color();
    printf("  --------------------------------------------------------------------\n");
}

// 输出一位会员的完整信息
void printMember(const Member* p)
{
    printf("会员编号：M%d\n", p->id);
    printf("会员姓名：%s\n", p->name);
    printf("手机号码：%s\n", p->phone);
    printf("所在城市：%s\n", p->city);
    levelColor(p->level);
    printf("会员等级：%s\n", p->level);
    color();
    printf("姓名首字母：%c\n\n", p->initial);
}

// 紧凑列表保留六项资料。超长字段切换到完整档案，避免截断中文。
int fitsRow(const Member* p)
{
    return strlen(p->name) <= 14 && strlen(p->city) <= 12 &&
           strlen(p->level) <= 10;
}

void rosterHeader(void)
{
    printf("  %-4s %-11s %-14s %-12s %-12s %-10s %s\n",
        "下标", "编号", "姓名", "手机", "城市", "等级", "字母");
}

void rosterRow(int slot, const Member* p)
{
    if (!fitsRow(p))
    {
        printf("  存储下标：%d\n", slot);
        printMember(p);
        return;
    }
    printf("  %4d M%-10d %-14s %-12s %-12s ", slot, p->id, p->name, p->phone, p->city);
    levelColor(p->level);
    printf("%-10s", p->level);
    color();
    printf(" %c\n", p->initial);
}

void printAllMembers(const HashSlot table[])
{
    title("全部会员  /  按开放表下标排列");
    int count = 0;
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        if (table[i].state != USED) continue;
        if (!count) rosterHeader();
        rosterRow(i, &table[i].data);
        count++;
    }

    if (count) printf("  共显示 %d 名会员。\n", count);
    else printf("  暂无会员，选择 1 新增。\n");
}

// 修改副本，保留原来的白银档案供后续查重测试使用
void testUpdateMember(HashSlot table[], const Member* original)
{
    Member edited = *original;
    snprintf(edited.level, sizeof(edited.level), "黄金");

    if (updateMember(table, &edited))
    {
        printf("会员信息修改成功！\n");
    }
    else
    {
        printf("修改失败，会员不存在！\n");
    }
}

// 删除李明后，王强和张伟的查找路径都会经过下标 1
void testDeleteAndFind(HashSlot table[])
{
    if (deleteMember(table, 1002))
    {
        printf("删除成功！\n");
    }
    else
    {
        printf("删除失败，会员不存在！\n");
    }

    printf("李明的查找结果：%d\n", findMember(table, 1002));
    printf("王强的查找结果：%d\n", findMember(table, 1012));

    int pos = findMember(table, 1023);
    if (pos >= 0)
    {
        printf("查找成功，会员存储在下标：%d\n", pos);
        printMember(&table[pos].data);
    }
    else
    {
        printf("未找到该会员！\n");
    }

    printf("查找9999的结果：%d\n", findMember(table, 9999));
    printf("再次删除李明的结果：%d\n", deleteMember(table, 1002));
}

// 先拒绝重复编号，再让新会员复用李明留下的位置
void testSlotReuse(HashSlot table[], const Member* original)
{
    int result = insertMember(table, original);
    printf("再次插入%s的结果：%d\n", original->name, result);

    const Member zhaoMin = { 1034, "赵敏", "00000000005", "武汉", "普通", 'Z' };
    int index = insertMember(table, &zhaoMin);
    printf("%s的插入结果：%d\n", zhaoMin.name, index);
}

// 链地址法插入会员
int insertChainMember(Node* buckets[], const Member* p)
{
    // 检查会员编号是否合法
    if (p->id <= 0)
        return -3;

    // 计算哈希地址
    int index = hashFunction(p->id);

    // 从当前桶的第一个结点开始查重
    Node* cur = buckets[index];

    while (cur != NULL)
    {
        if (cur->data.id == p->id)
            return -2;

        cur = cur->next;
    }

    // 动态申请一个新结点
    Node* node = (Node*)malloc(sizeof(Node));

    // 判断内存申请是否成功
    if (node == NULL)
        return -1;

    // 存入会员信息
    node->data = *p;

    // 使用头插法连接链表
    node->next = buckets[index];
    buckets[index] = node;

    // 返回会员所在的桶下标
    return index;
}

// 链地址法查找会员
Node* findChainTraced(Node* buckets[], int id, SearchTrace* trace)
{
    if (trace) *trace = {};
    // 检查会员编号
    if (id <= 0)
        return NULL;

    // 计算哈希地址
    int index = hashFunction(id);

    // 获取对应桶的头结点
    Node* cur = buckets[index];

    // 遍历链表
    while (cur != NULL)
    {
        if (trace)
        {
            trace->path[trace->visits++] = cur->data.id;
            trace->comparisons++;
        }
        if (cur->data.id == id)
        {
            return cur;
        }

        cur = cur->next;
    }

    // 未找到会员
    return NULL;
}

Node* findChainMember(Node* buckets[], int id)
{
    return findChainTraced(buckets, id, NULL);
}

// 链地址法修改会员
int updateChainMember(Node* buckets[], const Member* p)
{
    // 查找目标会员
    Node* cur = findChainMember(buckets, p->id);

    // 会员不存在
    if (cur == NULL)
    {
        return 0;
    }

    // 更新会员资料
    cur->data = *p;

    return 1;
}

// 链地址法删除会员
int deleteChainMember(Node* buckets[], int id)
{
    // 检查会员编号
    if (id <= 0)
        return 0;

    // 计算哈希地址
    int index = hashFunction(id);

    // 定义前驱指针和当前指针
    Node* prev = NULL;
    Node* cur = buckets[index];

    // 查找目标会员
    while (cur != NULL && cur->data.id != id)
    {
        prev = cur;
        cur = cur->next;
    }

    // 会员不存在
    if (cur == NULL)
    {
        return 0;
    }

    // 情况一：删除头结点
    if (prev == NULL)
    {
        buckets[index] = cur->next;
    }
    // 情况二：删除中间结点或尾结点
    else
    {
        prev->next = cur->next;
    }

    // 释放目标结点
    free(cur);

    return 1;
}

// 释放链地址哈希表的全部结点
void clearChainTable(Node* buckets[])
{
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        while (buckets[i] != NULL)
        {
            // 保存当前头结点
            Node* old = buckets[i];

            // 让头指针指向下一个结点
            buckets[i] = old->next;

            // 释放原来的头结点
            free(old);
        }
    }
}

// 同步插入会员
int insertBoth(MemberSystem* db, const Member* p)
{
    // 第一步：插入链地址哈希表
    int bucket = insertChainMember(db->buckets, p);

    // 内存申请失败
    if (bucket == -1)
        return -4;

    // 编号重复或编号非法
    if (bucket < 0)
        return bucket;

    // 第二步：插入开放地址哈希表
    int pos = insertMember(db->table, p);

    // 开放地址法插入失败，撤销链表中的插入
    if (pos < 0)
    {
        deleteChainMember(db->buckets, p->id);
    }
    else
        db->dirty = 1;

    return pos;
}

// 同步修改会员
int updateBoth(MemberSystem* db, const Member* p)
{
    // 查找开放地址表中的会员
    int pos = findMember(db->table, p->id);

    if (pos < 0)
        return 0;

    // 修改链地址表
    if (!updateChainMember(db->buckets, p))
        return 0;

    // 修改开放地址表
    db->table[pos].data = *p;
    db->dirty = 1;

    return 1;
}

// 同步删除会员
int deleteBoth(MemberSystem* db, int id)
{
    // 查找开放地址表
    int pos = findMember(db->table, id);

    if (pos < 0)
        return 0;

    // 删除链地址表中的会员
    if (!deleteChainMember(db->buckets, id))
        return 0;

    // 开放地址表设置删除标记
    db->table[pos].state = DELETED;
    db->dirty = 1;

    return 1;
}

// 同时显示两张哈希表中的查找结果
void showBoth(MemberSystem* db, int id)
{
    // 开放地址法查找
    int pos = findMember(db->table, id);

    // 链地址法查找
    Node* node = findChainMember(db->buckets, id);

    printf("会员编号：M%d\n", id);

    // 输出开放地址法结果
    if (pos >= 0)
    {
        printf("开放地址表：下标%d，%s，%s\n",
            pos,
            db->table[pos].data.name,
            db->table[pos].data.level);
    }
    else
    {
        printf("开放地址表：未找到\n");
    }

    // 输出链地址法结果
    if (node != NULL)
    {
        printf("链地址表：桶%d，%s，%s\n",
            hashFunction(id),
            node->data.name,
            node->data.level);
    }
    else
    {
        printf("链地址表：未找到\n");
    }
}

// 测试链地址法
void testChain(const Member members[], int count)
{
    // 初始化链地址哈希表
    Node* buckets[TABLE_SIZE] = { NULL };

    printf("\n========== 链地址法 ==========\n");

    // 依次插入会员
    for (int i = 0; i < count; i++)
    {
        int result = insertChainMember(buckets, &members[i]);

        printf("%s的插入结果：%d\n",
            members[i].name, result);
    }

    // 遍历所有桶
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        Node* cur = buckets[i];

        // 跳过空桶
        if (cur == NULL)
            continue;

        printf("桶 %d", i);

        // 遍历当前桶中的链表
        while (cur != NULL)
        {
            printf(" -> %s(%d)",
                cur->data.name, cur->data.id);

            cur = cur->next;
        }

        printf(" -> NULL\n");
    }

    // 测试结束，释放内存
    clearChainTable(buckets);
}

// 按顺序复用同一张表进行开放地址法测试
void runMemberTests(HashSlot table[])
{
    const Member wangQiang = { 1012, "王强", "00000000003", "上海", "白银", 'W' };
    const Member members[] = {
        { 1001, "陈晨", "00000000001", "北京", "黄金", 'C' },
        { 1002, "李明", "00000000002", "郑州", "钻石", 'L' },
        wangQiang,
        { 1023, "张伟", "00000000004", "杭州", "黄金", 'Z' },
        { 1001, "刘洋", "00000000006", "南京", "普通", 'L' }  // 与陈晨编号重复
    };

    const int count = sizeof(members) / sizeof(members[0]);
    for (int i = 0; i < count; i++)
    {
        int index = insertMember(table, &members[i]);
        printf("%s的插入结果：%d\n", members[i].name, index);
    }

    testChain(members, count);

    testUpdateMember(table, &wangQiang);
    testDeleteAndFind(table);
    testSlotReuse(table, &wangQiang);
}

// 读取一整行，输入太长时丢弃整行并重新提示。
// 返回 0 表示输入结束。容量按字节计算，最后一个字节留给 '\0'。
int readLine(const char* prompt, char text[], size_t capacity)
{
    char line[256];

    while (1)
    {
        printf("%s", prompt);
        fflush(stdout);
        if (fgets(line, sizeof(line), stdin) == NULL)
            return 0;

        // 如果一整行没有读完，清掉剩余输入，避免它被当作下一题的答案。
        if (strchr(line, '\n') == NULL && !feof(stdin))
        {
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF)
            {
                // 逐个读到行尾
            }
            printf("这一行太长，请重新输入。\n");
            continue;
        }

        line[strcspn(line, "\r\n")] = '\0';
        char* start = line + strspn(line, " \t");
        size_t length = strlen(start);
        while (length > 0 && (start[length - 1] == ' ' || start[length - 1] == '\t'))
            start[--length] = '\0';

        if (length >= capacity)
        {
            printf("内容过长，最多可输入 %zu 个字节。\n", capacity - 1);
            continue;
        }

        memcpy(text, start, length + 1);
        return 1;
    }
}

// 主菜单有两位数选项。整行必须为十进制数字，输入结束返回 0。
int readChoice(const char* prompt, int maximum)
{
    char text[16];
    while (readLine(prompt, text, sizeof(text)))
    {
        if (text[0] && strspn(text, "0123456789") == strlen(text))
        {
            errno = 0;
            long value = strtol(text, NULL, 10);
            if (errno != ERANGE && value >= 0 && value <= maximum)
                return (int)value;
        }
        printf("请输入 0 到 %d 之间的菜单编号。\n", maximum);
    }
    return 0;
}

// 编号可以写成 1001 或 M1001。只允许正整数，空行取消。
int readMemberId(void)
{
    char text[32];
    while (readLine("会员编号（回车取消）：", text, sizeof(text)))
    {
        if (text[0] == '\0') return 0;

        const char* digits = text;
        if (*digits == 'M' || *digits == 'm') digits++;

        // strtol 转换十进制整数。先检查字符，再检查数值是否越界。
        if (*digits != '\0' && strspn(digits, "0123456789") == strlen(digits))
        {
            errno = 0;
            long id = strtol(digits, NULL, 10);
            if (errno != ERANGE && id > 0 && id <= INT_MAX)
                return (int)id;
        }
        printf("编号应为正整数，例如 1001 或 M1001。\n");
    }
    return 0;
}

// 读取不能为空的内容
int readRequired(const char* prompt, char text[], size_t capacity)
{
    while (readLine(prompt, text, capacity))
    {
        if (text[0] == '\0')
            printf("此项不能为空。\n");
        else if (strchr(text, '\t') != NULL)
            printf("字段中不能含制表符，请使用普通空格。\n");
        else
            return 1;
    }
    return 0;
}

// 读取并检查手机号
int readPhone(Member* p)
{
    while (readLine("手机号（11 位数字）：", p->phone, sizeof(p->phone)))
    {
        if (strlen(p->phone) == 11 &&
            strspn(p->phone, "0123456789") == 11)
        {
            return 1;
        }

        printf("手机号格式不正确，请重新输入。\n");
    }
    return 0;
}

// 读取姓名拼音首字母
int readInitial(Member* p)
{
    char text[8];

    while (readLine("姓名拼音首字母（A-Z）：", text, sizeof(text)))
    {
        char ch = text[0];

        // 将小写字母转换为大写字母
        if (ch >= 'a' && ch <= 'z')
            ch = (char)(ch - 'a' + 'A');

        // 检查是否为单个英文字母
        if (ch >= 'A' && ch <= 'Z' && text[1] == '\0')
        {
            p->initial = ch;
            return 1;
        }

        printf("请输入一个英文字母。\n");
    }
    return 0;
}

// 本程序用 CP936 保存姓名。先转成宽字符，避免把汉字拆成两个字节。
// 只推断分组用的首字母。返回 '\0' 表示未识别，交给录入者填写。
char detectInitial(const char* name)
{
    wchar_t text[sizeof(Member::name)];
    if (MultiByteToWideChar(936, MB_ERR_INVALID_CHARS, name, -1, text, _countof(text)) < 2)
        return '\0';

    if (text[0] >= L'a' && text[0] <= L'z')
        return (char)(text[0] - L'a' + 'A');
    if (text[0] >= L'A' && text[0] <= L'Z')
        return (char)text[0];

    // 先查复姓。例如“万”读 Wan，“万俟”读 Moqi。
    static const struct { const wchar_t* surname; char initial; } compound[] = {
        { L"万俟", 'M' }, { L"单于", 'C' }, { L"尉迟", 'Y' }, { L"长孙", 'Z' },
        { L"欧阳", 'O' }, { L"司马", 'S' }, { L"上官", 'S' }, { L"诸葛", 'Z' },
        { L"慕容", 'M' }, { L"令狐", 'L' }, { L"夏侯", 'X' }, { L"东方", 'D' }
    };
    for (int i = 0; i < (int)_countof(compound); i++)
        if (wcsncmp(text, compound[i].surname, 2) == 0)
            return compound[i].initial;

    // 每组收录同一首字母的常见姓氏，多音字按常见姓氏读音分组。
    static const struct { char initial; const wchar_t* surnames; } groups[] = {
        { 'A', L"安艾敖阿" },
        { 'B', L"白毕包鲍贝卜边柏班薄巴步卞别布邴百" },
        { 'C', L"陈程曹崔蔡常成柴池车楚迟昌褚丛晁淳巢储岑初崇苍" },
        { 'D', L"杜丁邓董戴段邸狄窦刁党东代刀都" },
        { 'E', L"鄂" },
        { 'F', L"冯范方傅付樊费房凤封丰符伏扶富法奉" },
        { 'G', L"郭高顾龚葛关耿甘巩管谷桂宫戈盖公苟郜古干贡国光过" },
        { 'H', L"黄胡何韩贺郝侯洪霍华海杭花哈扈惠衡和邯红滑" },
        { 'J', L"蒋姜江金贾纪季景焦吉靳姬简井晋鞠荆经计冀居家暨嵇揭郏" },
        { 'K', L"孔康柯寇匡阚蒯况空" },
        { 'L', L"李刘林罗梁吕陆卢廖雷黎赖龙鲁骆兰柳蓝凌廉冷路娄连郎厉劳蔺栾练栗郦禄楼" },
        { 'M', L"马孟毛莫梅苗牟穆缪明麦闵蒙满茅米门麻宓牧" },
        { 'N', L"牛宁聂倪钮南农年那能" },
        { 'O', L"欧区" },
        { 'P', L"潘彭裴庞蒲皮平朴浦蓬濮" },
        { 'Q', L"钱秦邱丘齐乔祁曲戚仇屈强瞿秋全权" },
        { 'R', L"任阮冉荣饶芮容戎茹汝融" },
        { 'S', L"孙宋沈苏石施邵史单舒沙盛申商尚时师司水桑寿隋帅束慎" },
        { 'T', L"唐田谭陶汤童滕佟涂屠谈台覃邰" },
        { 'W', L"王吴魏汪武万韦温文翁巫卫伍闻乌危沃尉邬蔚宛毋" },
        { 'X', L"徐许谢肖萧夏薛熊向邢辛席解项修荀宣须奚" },
        { 'Y', L"杨袁余叶于姚阎严尹易颜俞殷燕游岳尤晏云闫郁喻乐虞禹伊於印应羊" },
        { 'Z', L"张赵周朱郑曾邹钟庄章詹仲祝甄翟左卓宗祖臧查展湛诸" }
    };
    for (int i = 0; i < (int)_countof(groups); i++)
        if (wcschr(groups[i].surnames, text[0]) != NULL)
            return groups[i].initial;

    return '\0';
}

// 新增和改名共用这一步；分组检索和人工更正仍使用 readInitial。
int fillInitial(Member* p)
{
    char initial = detectInitial(p->name);
    if (initial == '\0')
    {
        printf("未识别该姓氏，请手动填写首字母。\n");
        return readInitial(p);
    }

    p->initial = initial;
    printf("自动识别姓名首字母：%c（如需更正，选择修改资料中的第 5 项）\n", initial);
    return 1;
}

// 通过键盘新增会员
void addFromInput(MemberSystem* db)
{
    // 创建一个临时会员
    Member m = {};

    // 输入会员编号
    m.id = readMemberId();

    // 用户取消操作
    if (m.id == 0)
        return;

    // 检查会员编号是否重复
    if (findMember(db->table, m.id) >= 0)
    {
        printf("编号 M%d 已存在，请使用其他编号。\n", m.id);
        return;
    }

    // 依次输入会员信息
    if (!readRequired("姓名：", m.name, sizeof(m.name)))
        return;

    if (!readPhone(&m))
        return;

    if (!readRequired("城市：", m.city, sizeof(m.city)))
        return;

    if (!readRequired("会员等级：", m.level, sizeof(m.level)))
        return;

    if (!fillInitial(&m))
        return;

    // 同步插入两张哈希表
    int pos = insertBoth(db, &m);

    // 判断插入结果
    if (pos >= 0)
    {
        printf("新增成功。M%d %s，开放表下标 %d，链地址桶 %d。\n",
            m.id, m.name, pos, hashFunction(m.id));
    }
    else if (pos == -1)
        printf("二次探测路径没有可用位置，两张表均未新增该会员。可选择 11 检查槽位。\n");
    else if (pos == -2)
        printf("会员编号重复。\n");
    else if (pos == -3)
        printf("会员编号非法。\n");
    else
        printf("内存不足，无法新增会员。\n");
}

// 顺序查找的对照组：按槽号顺序遍历有效会员，只统计编号之间的比较。
int findSequential(const HashSlot table[], int id, int* comparisons)
{
    *comparisons = 0;
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        if (table[i].state != USED) continue;
        (*comparisons)++;
        if (table[i].data.id == id) return i;
    }
    return -1;
}

// 功能 2 中展示实际路径。查找失败时也保留最后一步。
void showSearchPath(const HashSlot table[], int id, const SearchTrace* open,
                    const SearchTrace* chain, int linear)
{
    printf("\n查找 M%d    初始地址  %d %% %d = %d\n",
        id, id, TABLE_SIZE, hashFunction(id));
    printf("二次探测  ");
    for (int i = 0; i < open->visits; i++)
    {
        int pos = open->path[i];
        if (i > 0) printf(" -> ");
        printf("[%d]", pos);
        if (table[pos].state == DELETED) printf("已删");
        if (table[pos].state == EMPTY) printf("空");
    }
    printf("\n链地址法  桶 %d", hashFunction(id));
    for (int i = 0; i < chain->visits; i++)
        printf(" -> M%d", chain->path[i]);
    if (chain->visits == 0 || chain->path[chain->visits - 1] != id)
        printf(" -> NULL");
    printf("\n开放表探测 %d 次    编号比较：开放表 %d，链表 %d，顺序 %d\n\n",
        open->visits, open->comparisons, chain->comparisons, linear);
}

typedef struct
{
    int samples;
    int probes;
    int openKeys;
    int chainKeys;
    int linearKeys;
} SearchStats;

// 对同一编号分别做三次查找，校验结果后才计入总数。
int measureSearch(MemberSystem* db, int id, int expected, SearchStats* sum)
{
    SearchTrace open = {}, chain = {};
    int linear = 0;
    int pos = findOpenTraced(db->table, id, &open);
    Node* node = findChainTraced(db->buckets, id, &chain);
    int seq = findSequential(db->table, id, &linear);
    if (pos != expected || seq != expected || (node != NULL) != (expected >= 0))
        return 0;

    sum->samples++;
    sum->probes += open.visits;
    sum->openKeys += open.comparisons;
    sum->chainKeys += chain.comparisons;
    sum->linearKeys += linear;
    return 1;
}

int chainLength(const Node* head)
{
    int n = 0;
    for (const Node* p = head; p; p = p->next) n++;
    return n;
}

int memberCount(const HashSlot table[])
{
    int n = 0;
    for (int i = 0; i < TABLE_SIZE; i++)
        if (table[i].state == USED) n++;
    return n;
}

void printAverages(const char* label, const SearchStats* stats)
{
    if (stats->samples == 0)
    {
        printf("  %s     0     暂无样本\n", label);
        return;
    }

    double n = stats->samples;
    printf("  %s   %3d   %10.2f  %10.2f  %10.2f  %10.2f\n",
        label, stats->samples, stats->probes / n, stats->openKeys / n,
        stats->chainKeys / n, stats->linearKeys / n);
}

// 功能 9：等概率查每个有效编号，再为每个初始地址选一个不存在的编号。
void showPerformance(MemberSystem* db)
{
    int deleted = 0, occupied = 0, longest = 0;
    SearchStats hits = {}, misses = {};
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        const HashSlot* slot = &db->table[i];
        if (slot->state == DELETED) deleted++;
        if (slot->state == USED && !measureSearch(db, slot->data.id, i, &hits))
        {
            printf("编号 M%d 的查找结果不一致，请检查双表。\n", slot->data.id);
            return;
        }

        int length = chainLength(db->buckets[i]);
        if (length > 0) occupied++;
        if (length > longest) longest = length;

        // 每加一次表长，哈希地址不变。用顺序查找排除已有编号。
        int absent = TABLE_SIZE + i, ignored;
        while (findSequential(db->table, absent, &ignored) >= 0)
            absent += TABLE_SIZE;
        if (!measureSearch(db, absent, -1, &misses))
        {
            printf("未命中样本的查找结果不一致，请检查双表。\n");
            return;
        }
    }

    title("查找性能对比  /  当前档案的等权样本");
    printf("  装填因子 %d/%d = %.3f    删除标记 %d    空槽 %d\n",
        hits.samples, TABLE_SIZE, (double)hits.samples / TABLE_SIZE,
        deleted, TABLE_SIZE - hits.samples - deleted);
    printf("  非空桶 %d    最长链 %d    非空桶平均链长 %.2f\n",
        occupied, longest, occupied ? (double)hits.samples / occupied : 0.0);
    printf("\n  平均查找长度 ASL（次）\n");
    printf("  结果    样本     开放探测    开放比较    链表比较    顺序比较\n");
    printAverages("成功", &hits);
    printAverages("失败", &misses);
    printf("\n  成功：每名会员一次。失败：每个初始地址一个未登记编号。\n");
    printf("  探测包括空槽和已删槽，比较只计算实际核对会员编号的次数。\n");
}

// 通过键盘查询会员
void searchFromInput(MemberSystem* db)
{
    int id = readMemberId();

    if (id == 0)
        return;

    SearchTrace open = {}, chain = {};
    int linear = 0;
    int pos = findOpenTraced(db->table, id, &open);
    Node* node = findChainTraced(db->buckets, id, &chain);
    findSequential(db->table, id, &linear);
    showSearchPath(db->table, id, &open, &chain, linear);

    // 两张表均未找到
    if (pos < 0 && node == NULL)
    {
        printf("未找到会员 M%d。\n", id);
        return;
    }

    // 只有一张表找到
    if (pos < 0 || node == NULL)
    {
        printf("两张表的查找结果不一致，请检查同步操作。\n");
        return;
    }

    // 输出完整会员信息
    printf("开放表下标 %d，链地址桶 %d。\n",
        pos, hashFunction(id));

    printMember(&db->table[pos].data);
}

// 通过键盘修改会员资料
void editFromInput(MemberSystem* db)
{
    // 输入会员编号
    int id = readMemberId();

    if (id == 0)
        return;

    // 查找会员
    int pos = findMember(db->table, id);

    if (pos < 0)
    {
        printf("未找到会员 M%d。\n", id);
        return;
    }

    // 创建原会员的副本
    Member edited = db->table[pos].data;

    // 显示修改前的信息
    printMember(&edited);

    // 显示修改菜单
    printf("1. 姓名（自动识别首字母）\n");
    printf("2. 手机号\n");
    printf("3. 城市\n");
    printf("4. 等级\n");
    printf("5. 手动更正姓名首字母\n");
    printf("0. 取消\n");

    int field = readChoice("要修改哪一项？", 5);

    switch (field)
    {
    case 1:
        if (!readRequired("新姓名：",
            edited.name, sizeof(edited.name)))
            return;

        if (!fillInitial(&edited))
            return;

        break;

    case 2:
        if (!readPhone(&edited))
            return;

        break;

    case 3:
        if (!readRequired("新城市：",
            edited.city, sizeof(edited.city)))
            return;

        break;

    case 4:
        if (!readRequired("新会员等级：",
            edited.level, sizeof(edited.level)))
            return;

        break;

    case 5:
        if (!readInitial(&edited))
            return;

        break;

    case 0:
        return;
    }

    // 同步修改两张哈希表
    if (updateBoth(db, &edited))
    {
        printf("修改成功！\n");

        showBoth(db, id);
        printMember(&db->table[pos].data);
    }
    else
    {
        printf("修改失败，请检查两张表中的记录。\n");
    }
}

// 通过键盘删除会员
void deleteFromInput(MemberSystem* db)
{
    // 输入会员编号
    int id = readMemberId();

    if (id == 0)
        return;

    // 查找会员
    int pos = findMember(db->table, id);

    if (pos < 0)
    {
        printf("未找到会员 M%d。\n", id);
        return;
    }

    // 显示即将删除的会员
    printf("即将删除 M%d %s。\n",
        id, db->table[pos].data.name);

    // 二次确认
    if (readChoice("1 确认删除，0 取消：", 1) == 0)
    {
        printf("已取消删除。\n");
        return;
    }

    // 同步删除两张哈希表中的会员
    if (deleteBoth(db, id))
    {
        printf("已从两张表中删除 M%d。\n", id);
    }
    else
    {
        printf("删除失败，请检查两张表中的记录。\n");
    }
}

// 比较两个会员的先后顺序。姓名相同的会员按编号升序排列。
int comesBefore(const Member* a, const Member* b)
{
    int order = strcoll(a->name, b->name);
    if (order == 0)
        return a->id < b->id;

    return order < 0;
}

// 将新结点插入已有序的临时链表，返回插入后的表头。
Node* insertByName(Node* head, Node* node)
{
    // 空链表，或者新会员应排在第一位
    if (head == NULL || comesBefore(&node->data, &head->data))
    {
        node->next = head;
        return node;
    }

    // 找到插入位置的前一个结点
    Node* prev = head;
    while (prev->next != NULL && comesBefore(&prev->next->data, &node->data))
        prev = prev->next;

    // 先接好后面的链表，再把前一个结点指向新结点
    node->next = prev->next;
    prev->next = node;
    return head;
}

// 功能 6 传入 '\0' 显示全部，功能 7 传入指定的首字母
void printByInitial(const HashSlot table[], char target)
{
    int first = 0;
    int last = 25;
    if (target != '\0')
    {
        if (target < 'A' || target > 'Z')
        {
            printf("请输入 A 到 Z 的大写字母。\n");
            return;
        }

        first = target - 'A';
        last = first;
    }

    // 创建26个链表头指针
    Node* groups[26] = {};

    // 结点只在本次分组时使用，由局部数组提供，无需手动释放
    Node nodes[TABLE_SIZE] = {};

    // 统计实际显示的会员数量
    int total = 0;

    // 第一步：遍历原哈希表
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        // 跳过空位置和已删除的位置
        if (table[i].state != USED)
            continue;

        // 获取姓名拼音首字母
        char initial = table[i].data.initial;

        // 检查首字母是否合法
        if (initial < 'A' || initial > 'Z')
        {
            printf("M%d 的首字母无效，已跳过。\n",
                table[i].data.id);

            continue;
        }

        // 单字母检索时，只为目标组建立临时链表
        if (target != '\0' && initial != target)
            continue;

        // 计算首字母对应的桶编号
        int k = initial - 'A';

        // 获取一个临时结点
        Node* node = &nodes[i];

        // 复制会员档案
        node->data = table[i].data;

        // 每插入一名会员，就让所在组保持有序
        groups[k] = insertByName(groups[k], node);
    }

    // 第二步：遍历全部桶，或只访问指定的桶
    for (int k = first; k <= last; k++)
    {
        Node* cur = groups[k];

        // 跳过没有会员的分组
        if (cur == NULL)
            continue;

        // 输出分组标题
        color(CYAN);
        printf("\n===== %c 组 =====\n", 'A' + k);
        color();
        rosterHeader();

        // 遍历当前分组的链表
        while (cur != NULL)
        {
            // 临时数组 nodes 与原哈希表使用同一下标。
            rosterRow((int)(cur - nodes), &cur->data);
            total++;
            cur = cur->next;
        }
    }

    // 输出统计结果
    if (total > 0)
        printf("共显示 %d 名会员。\n", total);
    else if (target == '\0')
        printf("暂无可分组的会员。\n");
    else
        printf("未找到首字母为 %c 的会员。\n", target);
}

// 保存。文本中每行对应一个槽，字段用制表符分隔。
// 返回成功写入的会员数（可以为 0），写入失败返回 -1。
int writeSlots(FILE* fp, const HashSlot table[])
{
    int count = 0;
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        if (table[i].state == USED)
        {
            const Member* p = &table[i].data;
            if (fprintf(fp, "%d\tUSED\t%d\t%s\t%s\t%s\t%s\t%c\n",
                i, p->id, p->name, p->phone, p->city, p->level, p->initial) < 0)
                return -1;
            count++;
        }
        else
        {
            // 只写槽位和标记，不保存已删除会员的旧资料。
            const char* state = table[i].state == DELETED ? "DELETED" : "EMPTY";
            if (fprintf(fp, "%d\t%s\n", i, state) < 0)
                return -1;
        }
    }
    return count;
}

// 记录各桶从头到尾的槽号。只记录在用槽，不把内存地址写入文件。
// 这一步能让重启前后的链表查找路径和比较次数保持一致。
int writeChainOrder(FILE* fp, const MemberSystem* db, int expected)
{
    int seen[TABLE_SIZE] = {};
    int count = 0;
    if (fprintf(fp, "CHAIN") < 0) return 0;

    for (int k = 0; k < TABLE_SIZE; k++)
    {
        for (const Node* p = db->buckets[k]; p != NULL; p = p->next)
        {
            int pos = findMember(db->table, p->data.id);
            if (pos < 0 || seen[pos] || hashFunction(p->data.id) != k) return 0;
            seen[pos] = 1;
            if (fprintf(fp, "\t%d", pos) < 0) return 0;
            count++;
        }
    }
    return count == expected && fputc('\n', fp) != EOF;
}

// 文件放在程序的工作目录中，打印完整路径方便在 VS 里找到它。
void showFilePath(void)
{
    char path[MAX_PATH];
    if (_fullpath(path, MEMBER_FILE, sizeof(path)) != NULL)
        printf("数据文件：%s\n", path);
    else
        printf("数据文件：%s（当前工作目录）\n", MEMBER_FILE);
}

// 先在同一目录写临时文件，完整写入并成功关闭后再替换原文件。
int saveMembers(MemberSystem* db)
{
    char tempPath[MAX_PATH];
    if (GetTempFileNameA(".", "mem", 0, tempPath) == 0)
    {
        printf("保存失败，无法在工作目录创建临时文件。\n");
        return 0;
    }

    FILE* fp = NULL;
    if (fopen_s(&fp, tempPath, "w") != 0)
    {
        DeleteFileA(tempPath);
        printf("保存失败，无法打开临时文件。\n");
        return 0;
    }

    int count = writeSlots(fp, db->table);
    if (count >= 0 && !writeChainOrder(fp, db, count))
        count = -1;
    int closeResult = fclose(fp);
    if (count < 0 || closeResult != 0 ||
        !MoveFileExA(tempPath, MEMBER_FILE, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
    {
        DeleteFileA(tempPath);
        printf("保存失败，请检查文件权限和磁盘空间。\n");
        return 0;
    }

    db->dirty = 0;
    printf("保存成功，共 %d 名会员。\n", count);
    showFilePath();
    return 1;
}

// 读取。按制表符划分字段，保留姓名、城市中的普通空格。
int parseSlot(char line[], int index, HashSlot* slot)
{
    char* fields[8];
    int count = 1;
    fields[0] = line;

    for (char* p = line; *p != '\0'; p++)
    {
        if (*p == '\t')
        {
            if (count == 8) return 0;
            *p = '\0';
            fields[count++] = p + 1;
        }
    }

    // 每一行都必须与文件中的槽位顺序对应。
    char expected[16];
    snprintf(expected, sizeof(expected), "%d", index);
    if (count < 2 || strcmp(fields[0], expected) != 0) return 0;

    if (count == 2)
    {
        if (strcmp(fields[1], "EMPTY") == 0)
            slot->state = EMPTY;
        else if (strcmp(fields[1], "DELETED") == 0)
            slot->state = DELETED;
        else
            return 0;
        return 1;
    }

    if (count != 8 || strcmp(fields[1], "USED") != 0) return 0;
    for (int i = 2; i < 8; i++)
        if (fields[i][0] == '\0') return 0;

    if (strspn(fields[2], "0123456789") != strlen(fields[2])) return 0;
    errno = 0;
    long id = strtol(fields[2], NULL, 10);
    if (errno == ERANGE || id <= 0 || id > INT_MAX) return 0;

    Member m = {};
    if (strlen(fields[3]) >= sizeof(m.name) ||
        strlen(fields[4]) != 11 || strspn(fields[4], "0123456789") != 11 ||
        strlen(fields[5]) >= sizeof(m.city) ||
        strlen(fields[6]) >= sizeof(m.level) ||
        strlen(fields[7]) != 1 || fields[7][0] < 'A' || fields[7][0] > 'Z')
        return 0;

    m.id = (int)id;
    strcpy_s(m.name, sizeof(m.name), fields[3]);
    strcpy_s(m.phone, sizeof(m.phone), fields[4]);
    strcpy_s(m.city, sizeof(m.city), fields[5]);
    strcpy_s(m.level, sizeof(m.level), fields[6]);
    m.initial = fields[7][0];

    slot->data = m;
    slot->state = USED;
    return 1;
}

// 先完整恢复开放地址表，不能把槽位次序当作最初的插入次序。
int readSlots(FILE* fp, HashSlot table[])
{
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        char line[256];
        if (fgets(line, sizeof(line), fp) == NULL) return 0;

        // 二进制读入以检查截断、内嵌空字符或多余行，兼容 CRLF 和 LF。
        char* end = strchr(line, '\n');
        if (end == NULL) return 0;
        if (end > line && end[-1] == '\r') end--;
        *end = '\0';
        if (strchr(line, '\r') != NULL || !parseSlot(line, i, &table[i]))
            return 0;
    }
    return 1;
}

// 文件末行可选。旧版只有槽位记录，沿用原来的按槽号递增头插。
int readChainOrder(FILE* fp, const HashSlot table[], int order[])
{
    int count = 0;
    for (int i = 0; i < TABLE_SIZE; i++)
        if (table[i].state == USED) order[count++] = i;

    char line[256];
    if (fgets(line, sizeof(line), fp) == NULL)
        return feof(fp) && !ferror(fp) ? count : -1;

    char* end = strchr(line, '\n');
    if (!end || fgetc(fp) != EOF || ferror(fp)) return -1;
    if (end > line && end[-1] == '\r') end--;
    *end = '\0';
    if (strncmp(line, "CHAIN", 5) != 0) return -1;

    // 磁盘中为表头到表尾，重建时反向头插。检查重复、缺失及越界槽号。
    int seen[TABLE_SIZE] = {};
    char* p = line + 5;
    for (int i = count - 1; i >= 0; i--)
    {
        if (*p != '\t' || p[1] < '0' || p[1] > '9') return -1;
        long pos = strtol(p + 1, &p, 10);
        if (pos < 0 || pos >= TABLE_SIZE || table[pos].state != USED || seen[pos])
            return -1;
        order[i] = (int)pos;
        seen[pos] = 1;
    }
    return *p == '\0' ? count : -1;
}

// 返回 1 表示加载成功，0 表示首次运行（没有文件），-1 表示读取失败。
int loadMembers(MemberSystem* db)
{
    FILE* fp = NULL;
    errno_t err = fopen_s(&fp, MEMBER_FILE, "rb");
    if (err == ENOENT) return 0;
    if (err != 0) return -1;

    // 先在临时系统里检查数据，全部正确才交给主程序。
    MemberSystem temp = {};
    int order[TABLE_SIZE];
    int count = readSlots(fp, temp.table) ? readChainOrder(fp, temp.table, order) : -1;
    if (fclose(fp) != 0 || count < 0) return -1;

    for (int j = 0; j < count; j++)
    {
        int i = order[j];

        const Member* p = &temp.table[i].data;
        // 开放表应能按编号查回原位置。为链表分配新结点，不读取旧指针。
        if (findMember(temp.table, p->id) != i ||
            insertChainMember(temp.buckets, p) < 0)
        {
            clearChainTable(temp.buckets);
            return -1;
        }
    }

    clearChainTable(db->buckets);
    *db = temp;
    printf("加载成功，共 %d 名会员。\n", count);
    return 1;
}

// 使用宽字符进行子串匹配，避免把汉字的半个字节序列误判为英文。
int matchesKeyword(const Member* p, const wchar_t* key)
{
    char fields[96];
    snprintf(fields, sizeof(fields), "M%d\n%s\n%s", p->id, p->name, p->phone);
    wchar_t text[96];
    if (!MultiByteToWideChar(936, 0, fields, -1, text, 96)) return 0;
    size_t n = wcslen(key);
    for (int i = 0; text[i]; i++)
        if (_wcsnicmp(text + i, key, n) == 0) return 1;
    return n == 0;
}

void showMatches(const HashSlot table[], const wchar_t* key)
{
    int count = 0;
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        if (table[i].state != USED || !matchesKeyword(&table[i].data, key))
            continue;
        if (count == 0) rosterHeader();
        rosterRow(i, &table[i].data);
        count++;
    }
    if (count) printf("  匹配 %d 名会员。\n", count);
    else printf("  没有匹配的会员。\n");
}

// 正常控制台逐字筛选。窄窗口、超长字段或重定向输入时采用整行查询。
int liveSearch(const HashSlot table[])
{
    CONSOLE_SCREEN_BUFFER_INFO info;
    const int rows = TABLE_SIZE + 3;
    if (!interactive || !GetConsoleScreenBufferInfo(consoleOut, &info) ||
        info.srWindow.Right - info.srWindow.Left + 1 < 78 ||
        info.srWindow.Bottom - info.srWindow.Top + 1 < rows + 4)
        return 0;
    for (int i = 0; i < TABLE_SIZE; i++)
        if (table[i].state == USED && !fitsRow(&table[i].data)) return 0;

    printf("  输入时筛选    回车保留结果    Esc 返回    退格删除\n");
    for (int i = 0; i < rows; i++) putchar('\n');
    fflush(stdout);
    if (!GetConsoleScreenBufferInfo(consoleOut, &info) || info.dwCursorPosition.Y < rows)
        return 0;
    COORD bottom = info.dwCursorPosition;
    COORD start = { 0, (SHORT)(bottom.Y - rows) };
    wchar_t key[51] = {};
    int used = 0;
    for (;;)
    {
        char shown[64];
        if (!WideCharToMultiByte(936, 0, key, -1, shown, sizeof(shown), NULL, NULL))
            return 0;
        DWORD filled;
        FillConsoleOutputCharacterW(consoleOut, L' ', rows * info.dwSize.X, start, &filled);
        if (!SetConsoleCursorPosition(consoleOut, start)) return 0;
        printf("  搜索 > %s", shown);
        fflush(stdout);
        CONSOLE_SCREEN_BUFFER_INFO prompt;
        if (!GetConsoleScreenBufferInfo(consoleOut, &prompt)) return 0;
        putchar('\n');
        showMatches(table, key);
        fflush(stdout);
        SetConsoleCursorPosition(consoleOut, prompt.dwCursorPosition);
        wint_t ch = _getwch();
        if (ch == 0 || ch == 0xe0) { _getwch(); continue; }
        if (ch == L'\r' || ch == L'\n' || ch == 27 || ch == WEOF)
        {
            if (ch == 27)
                FillConsoleOutputCharacterW(consoleOut, L' ', rows * info.dwSize.X, start, &filled);
            SetConsoleCursorPosition(consoleOut, ch == 27 ? start : bottom);
            return 1;
        }
        if (ch == L'\b')
        {
            if (used > 0) key[--used] = 0;
        }
        else if (ch >= L' ' && used < 50)
        {
            key[used++] = (wchar_t)ch;
            key[used] = 0;
            // 字符串不超过 50 个字节，留出提示符与终端边距。
            if (WideCharToMultiByte(936, 0, key, -1, NULL, 0, NULL, NULL) > 51)
                key[--used] = 0;
        }
    }
}

void searchKeyword(const HashSlot table[])
{
    title("关键词搜索  /  编号、姓名或手机号片段");
    if (liveSearch(table)) return;
    char text[51];
    if (!readLine("关键词（回车返回）：", text, sizeof(text)) || !text[0]) return;
    wchar_t key[51];
    if (MultiByteToWideChar(936, 0, text, -1, key, 51))
        showMatches(table, key);
}

// 按同一行号并排查看两种结构。桶号是初始地址，槽号是探测后的位置。
void showStructure(const MemberSystem* db)
{
    title("双表结构  /  按编号取余，冲突时依次尝试平方偏移");
    printf("  下标   开放表                 链长   链地址表（表头在左）\n");
    for (int i = 0; i < TABLE_SIZE; i++)
    {
        const HashSlot* slot = &db->table[i];
        printf("  [%2d]   ", i);
        if (slot->state == USED)
        {
            color(GREEN);
            printf("M%-10d 原址 %2d", slot->data.id, hashFunction(slot->data.id));
        }
        else
        {
            if (slot->state == DELETED) color(GOLD);
            printf("%-19s", slot->state == DELETED ? "DELETED" : "EMPTY");
        }
        color();
        const Node* cur = db->buckets[i];
        printf("     %3d   ", chainLength(cur));
        for (; cur != NULL; cur = cur->next)
            printf("M%d -> ", cur->data.id);
        printf("NULL\n");
    }
    printf("  EMPTY 可结束未命中查找，DELETED 需继续探测。选择 2 查看具体路径。\n");
}

void menuItem(int key, const char* name)
{
    color(key == 0 ? GOLD : CYAN);
    printf("  [%2d] ", key);
    color();
    printf("%-16s", name);
}

void showMenu(const MemberSystem* db)
{
    int count = memberCount(db->table);
    color(CYAN);
    printf("\n  会员客户档案管理系统");
    color();
    printf("     会员 %d / %d    装填 %.1f%%    ", count, TABLE_SIZE, 100.0 * count / TABLE_SIZE);
    color(db->dirty ? GOLD : GREEN);
    printf("%s\n", db->dirty ? "待保存" : "已保存");
    color();
    printf("  --------------------------------------------------------------------\n");
    menuItem(1, "新增会员"); menuItem(2, "编号查找"); menuItem(3, "修改资料"); putchar('\n');
    menuItem(4, "删除会员"); menuItem(5, "显示全部"); menuItem(6, "按首字母分组"); putchar('\n');
    menuItem(7, "按首字母检索"); menuItem(8, "保存到文件"); menuItem(9, "性能对比"); putchar('\n');
    menuItem(10, "关键词搜索"); menuItem(11, "双表结构"); menuItem(0, "保存并退出"); putchar('\n');
    printf("  --------------------------------------------------------------------\n");
}

// 运行会员管理菜单
void runMenu(MemberSystem* db)
{
    while (1)
    {
        if (feof(stdin) || ferror(stdin))
            return;

        showMenu(db);

        int choice = readChoice("请选择功能：", 11);

        switch (choice)
        {
        case 1:
            addFromInput(db);
            break;

        case 2:
            searchFromInput(db);
            break;

        case 3:
            editFromInput(db);
            break;

        case 4:
            deleteFromInput(db);
            break;

        case 5:
            printAllMembers(db->table);
            break;

        case 6:
            printByInitial(db->table, '\0');
            break;

        case 7:
        {
            // 复用首字母校验和小写转大写，查询条件不会写入会员表
            Member query = {};
            if (readInitial(&query))
                printByInitial(db->table, query.initial);
            break;
        }

        case 8:
            saveMembers(db);
            break;

        case 9:
            showPerformance(db);
            break;

        case 10:
            searchKeyword(db->table);
            break;

        case 11:
            showStructure(db);
            break;

        case 0:
            // 主动选 0 才自动保存，输入流中断时不覆盖磁盘文件。
            if (feof(stdin) || ferror(stdin)) return;
            if (!db->dirty || saveMembers(db)) return;
            if (readChoice("1 返回菜单重试，0 放弃本次更改并退出：", 1) == 0)
                return;
            break;
        }
    }
}

int main(void)
{
    initConsole();
    // 只设置字符串比较规则，控制台输入输出沿用原来的编码。
    if (setlocale(LC_COLLATE, "zh-CN") == NULL)
        printf("未能启用简体中文排序，将按字符编码顺序比较姓名。\n");

    // 创建会员管理系统
    MemberSystem db = {};

    showFilePath();
    int result = loadMembers(&db);
    if (result < 0)
    {
        printf("加载失败，请检查数据文件及读取权限。为保护原文件，程序退出。\n");
        return 1;
    }

    if (result == 0)
    {
        printf("首次运行，载入四名测试会员。\n");
        // 只有数据文件不存在，才加入四名测试会员。
        Member m1 = {
            1001, "陈晨", "00000000001",
            "北京", "黄金", 'C'
        };

        Member m2 = {
            1002, "李明", "00000000002",
            "郑州", "钻石", 'L'
        };

        Member m3 = {
            1012, "王强", "00000000003",
            "上海", "白银", 'W'
        };

        Member m4 = {
            1023, "张伟", "00000000004",
            "杭州", "黄金", 'Z'
        };

        if (insertBoth(&db, &m1) < 0 || insertBoth(&db, &m2) < 0 ||
            insertBoth(&db, &m3) < 0 || insertBoth(&db, &m4) < 0)
        {
            printf("测试会员初始化失败，程序退出。\n");
            clearChainTable(db.buckets);
            return 1;
        }
    }

    runMenu(&db);
    if (db.dirty) printf("本次未保存的更改已放弃。\n");
    clearChainTable(db.buckets);
    return 0;
}
