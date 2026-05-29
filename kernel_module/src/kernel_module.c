#include <linux/module.h>
#include <linux/kernel.h>
#include <asm/io.h>
#include <linux/proc_fs.h>
#include <linux/uaccess.h>

// Definicje adresów ...
#define SYKT_GPIO_BASE_ADDR 0x00100000
#define SYKT_GPIO_SIZE      0x8000
#define SYKT_EXIT           0x3333
#define SYKT_EXIT_CODE      0x7F

// Definicje adresów rejestrów
#define REG_ARG1_LOW      0x01B0
#define REG_ARG1_HIGH     0x01B8
#define REG_ARG2_LOW      0x01C0
#define REG_ARG2_HIGH     0x01C8
#define REG_CTRL          0x01E8
#define REG_STATUS        0x01D0
#define REG_RESULT_HIGH   0x01E0
#define REG_RESULT_LOW    0x01D8

// Definicje nazw plików
#define PROC_ARG1 "a1krma"
#define PROC_ARG2 "a2krma"
#define PROC_RES  "rekrma"
#define PROC_STAT "stkrma"
#define PROC_CTRL "ctkrma"

// Wskaźnik do przestrzeni MMIO modułu Verilog
static void __iomem *baseptr;

// Wpisy PROCFS
static struct proc_dir_entry *parent;
static struct proc_dir_entry *ent_a1;
static struct proc_dir_entry *ent_a2;
static struct proc_dir_entry *ent_re;
static struct proc_dir_entry *ent_st;
static struct proc_dir_entry *ent_ct;

// Makra do składania 64-bitowego wektora argumentu
#define SET_M_H(m) ((u32)(((u64)(m) >> 32) & 0x00003FFF))  // mantysa bity 45..32
#define SET_M_L(m) ((u32)((u64)(m) & 0xFFFFFFFF))           // mantysa bity 31..0
#define SET_S(s)   ((u32)(((u64)(s) & 0x1) << 14))          // znak na bicie 14 w High
#define SET_E_H(e) ((u32)(((u64)(e) & 0x1FFFF) << 15))      // eksponenta bity 31..15


static u8 Convert_from_text_s(const char *buf) {
    if(buf[0] == '-')
    {
        return 1;
    }
    return 0;
}

static long long Convert_from_text_e(const char *buf, size_t count) {
    int i;
    int e_index = 0;  // pozycja 'e'
    int dot_index = 0;  // pozycja '.'
    int nums_after_dot = 0; // liczba cyfr po kropce
    
    // szukanie pozycji 'e' i '.'
    for (i = 0; i < count; i++) {
        if (buf[i] == 'e') e_index = i;
        if (buf[i] == '.') dot_index = i;
    }
    
    nums_after_dot = e_index - dot_index - 1;
    
    // parsowanie eksponenty
    long long eksponenta = 0;
    int is_negative = 0;
    int start = e_index + 1;

    if (buf[start] == '-') { 
        is_negative = 1; start++; 
        }

    for (i = start; i < count && buf[i] >= '0' && buf[i] <= '9'; i++) {
        eksponenta = eksponenta * 10 + (buf[i] - '0');
    }

    if (is_negative) 
    {
        eksponenta = -eksponenta;
    }

    return eksponenta - nums_after_dot;
}

static u64 Convert_from_text_m(const char *buf, size_t count) {
    int i;
    int e_index = 0;  // pozycja 'e'
    int dot_index = 0;  // pozycja '.'
    
    // szukanie pozycji 'e' i '.'
    for (i = 0; i < count; i++) {
        if (buf[i] == 'e') e_index = i;
        if (buf[i] == '.') dot_index = i;
    }
    
    // parsowanie mantysy
    long long mantysa = 0;
    int is_negative = 0;
    int start = 0;
    if (buf[start] == '-') {
         is_negative = 1; start++; 
         }
    for (i = start;i<e_index;i++)
    {
        if(i == dot_index)
        {
            continue;
        }
        mantysa = mantysa * 10 + (buf[i] - '0');
    }
    return mantysa;
}
// Dzielenie przez 10 bez użycia operatora '/' 
static u64 divide_by_10(u64 n) {
    u64 result = 0;
    u64 powers[] = {1000000000000000ULL, 100000000000000ULL,
                    10000000000000ULL, 1000000000000ULL,
                    100000000000ULL, 10000000000ULL,
                    1000000000ULL, 100000000ULL, 10000000ULL,
                    1000000ULL, 100000ULL, 10000ULL,
                    1000ULL, 100ULL, 10ULL, 1ULL};
    u64 result_powers[] = {100000000000000ULL, 10000000000000ULL,
                    1000000000000ULL, 100000000000ULL,
                    10000000000ULL, 1000000000ULL,
                    100000000ULL, 10000000ULL, 1000000ULL,
                    100000ULL, 10000ULL, 1000ULL,
                    100ULL, 10ULL, 1ULL, 0ULL};
    int pi;
    // dla każdej potęgi odejmuj ile razy się da i dodaj odpowiadający wynik
    for (pi = 0; pi < 16; pi++) {
        while (n >= powers[pi]) {
            n -= powers[pi];
            result += result_powers[pi];
        }
    }
    return result;
}
static u32 Normalize_m(u64 mantysa, long long *e_correction) {
    // Normalizacja mantysy do maksymalnie 23 bitów (0x7FFFFF)
    // Każde dzielenie przez 10 zwiększa korektę eksponenty o 1
    *e_correction = 0;
   while (mantysa > 0x7FFFFF) {
    mantysa = divide_by_10(mantysa);
    (*e_correction)++;
}
    return (u32)mantysa;
}

static ssize_t a1_write(struct file *file, const char __user *ubuf, size_t count, loff_t *offset) {
    char buf[100];
    if (*offset > 0 || count > 100){
        return -EPERM;
        }
    if (copy_from_user(buf, ubuf, count)){
        return -EFAULT;
        }
    buf[count] = '\0';
    // walidacja - sprawdzenie czy jest 'e' i '.'
    int has_e = 0, has_dot = 0;
    int i;
    for (i = 0; i < count; i++) {
    if (buf[i] == 'e') 
	{
	   has_e = 1;
	}
    if (buf[i] == '.') 
	{
	   has_dot = 1;
	}
     	}
	if (!has_e || !has_dot) {
    printk(KERN_WARNING "Invalid input format\n");
    return -EINVAL;
	}
    // sprawdzenie czy składnia jest poprawna
	int start = (buf[0] == '-') ? 1 : 0;
        for (i = start; i < count-1; i++) {
        if (buf[i] != '.' && (buf[i] < '0' || buf[i] > '9') && buf[i] != 'e' && buf[i] != '-' && buf[i] != '\n') {
        printk(KERN_WARNING "Invalid character in input\n");
        return -EINVAL;
    }
        }
   // sprawdzenie czy pierwsza cyfra mantysy nie jest zerem
	int mstart = (buf[0] == '-') ? 1 : 0;
	if (buf[mstart] == '0') {
    	printk(KERN_WARNING "Invalid input: leading zero\n");
    	return -EINVAL;
	}

    u8  s = Convert_from_text_s(buf);
    u64 m = Convert_from_text_m(buf,count);
    long long e_corr = 0;
    m = Normalize_m(m, &e_corr); 
    long long e = Convert_from_text_e(buf, count) + e_corr;
	
    // składanie 32-bitowych wektorów i zapis do rejestrów Verilog
    u32 a1_h = SET_M_H(m);
    u32 a1_l = SET_M_L(m);
    a1_h = a1_h | SET_S(s);
    a1_h = a1_h | SET_E_H(e);
    writel(a1_h, baseptr + REG_ARG1_HIGH);
    writel(a1_l, baseptr + REG_ARG1_LOW);
    return count;
}

static ssize_t a2_write(struct file *file, const char __user *ubuf, size_t count, loff_t *offset) {
    char buf[100];
    if (*offset > 0 || count > 100)
        {
            return -EPERM;
        }
    if (copy_from_user(buf, ubuf, count))
        {
            return -EFAULT;
        }

    buf[count] = '\0';
    // walidacja - sprawdź czy jest 'e' i '.'
    int has_e = 0, has_dot = 0;
    int i;
    for (i = 0; i < count; i++) {
    if (buf[i] == 'e') 
        {
           has_e = 1;
        }
    if (buf[i] == '.') 
        {
           has_dot = 1;
        }
        }
        if (!has_e || !has_dot) {
    printk(KERN_WARNING "Invalid input format\n");
    return -EINVAL;
        }
    // sprawdzenie czy składnia jest poprawna
	int start = (buf[0] == '-') ? 1 : 0;
	for (i = start; i < count-1; i++) {
    	if (buf[i] != '.' && (buf[i] < '0' || buf[i] > '9') && buf[i] != 'e' && buf[i] != '-' && buf[i] != '\n') {
        printk(KERN_WARNING "Invalid character in input\n");
        return -EINVAL;
    }
	}
	// sprawdzenie czy pierwsza cyfra mantysy nie jest zerem
	int mstart = (buf[0] == '-') ? 1 : 0;
	if (buf[mstart] == '0') {
	printk(KERN_WARNING "Invalid input: leading zero\n");
	return -EINVAL;
	}
    u8  s = Convert_from_text_s(buf);
    u64 m = Convert_from_text_m(buf,count);
    long long e_corr = 0;
    m = Normalize_m(m, &e_corr); 
    long long e = Convert_from_text_e(buf, count) + e_corr;

    // składanie 32-bitowych wektorów i zapis do rejestrów Verilog
    u32 a2_h = SET_M_H(m);
    u32 a2_l = SET_M_L(m);
    a2_h = a2_h | SET_S(s);
    a2_h = a2_h | SET_E_H(e);

    writel(a2_h, baseptr + REG_ARG2_HIGH);
    writel(a2_l, baseptr + REG_ARG2_LOW);
    return count;
}

static ssize_t ct_write(struct file *file, const char __user *ubuf, size_t count, loff_t *offset) {
    char buf[100];
    // sprawdzenie poprawności offsetu i rozmiaru bufora
    if (*offset > 0 || count > 100)
        {
            return -EPERM;
        }
    if (copy_from_user(buf, ubuf, count))
        {
            return -EFAULT;
        }
    buf[count] = '\0';
    if(buf[0] == '1')
    {
        writel(1,baseptr + REG_CTRL);

    }
    return count;
}
static ssize_t re_read(struct file *file, char __user *ubuf, size_t count, loff_t *offset) {
    // zapobieganie wielokrotnemu odczytowi przez cat
    if (*offset > 0)
    {
        return 0;
    }

    u32 status = readl(baseptr + REG_STATUS);
    if (status != 1)   // obliczenie nie gotowe lub błąd
    {
    return -EBUSY; // lub inny kod błędu
    }
    
    // odczyt rejestrów wynikowych z Verilog
    u32 res_low = readl(baseptr + REG_RESULT_LOW);
    u32 res_high = readl(baseptr + REG_RESULT_HIGH);
    u64 result = ((u64)res_high << 32) | res_low;

    // wyciągnięcie pól
    u8 symbol     = (res_high >> 14) & 0x1;        // bit 46
    u64 mantysa  = result & 0x3FFFFFFFFFFF;        // bity 45..0
    s32 eksp_raw = (s32)(res_high) >> 15; // bity 63..47
    long long eksponenta = (long long)eksp_raw;

    u64 m = mantysa;
    char mantysa_str[20];
    mantysa_str[19] = '\0';
    int index = 0;

    // konwersja mantysy na string dziesiętny
    u64 powers[] = {1000000000000000ULL, 100000000000000ULL,
                10000000000000ULL, 1000000000000ULL,
                100000000000ULL, 10000000000ULL,
                1000000000ULL, 100000000ULL, 10000000ULL,
                1000000ULL, 100000ULL, 10000ULL,
                1000ULL, 100ULL, 10ULL, 1ULL};

    if (m == 0) {
        mantysa_str[index++] = '0';
    } else {
    int started = 0;
    int pi;
    for (pi = 0; pi < 16; pi++) {
        int digit = 0;
        while (m >= powers[pi]) {
            m -= powers[pi];
            digit++;
        }
        if (digit > 0 || started) {
            mantysa_str[index++] = '0' + digit;
            started = 1;
        }
    }
}
mantysa_str[index] = '\0';
int len = index;
long long eksponenta_wynik = eksponenta + (len - 1);
char buf[50];
int buflen;
    if (symbol == 1)
        {
        buflen = snprintf(buf, sizeof(buf), "-%c.%se%lld\n",
        mantysa_str[0], &mantysa_str[1], eksponenta_wynik);
        }
    else
        {
        buflen = snprintf(buf, sizeof(buf), "%c.%se%lld\n",
        mantysa_str[0], &mantysa_str[1], eksponenta_wynik);
        }
    if (copy_to_user(ubuf, buf, buflen))
        {
        return -EFAULT;
        }
    *offset = buflen;
    return buflen;
}
static ssize_t st_read(struct file *file, char __user *ubuf, size_t count, loff_t *offset) {
    if (*offset > 0)
	{
        return 0;
	}
    char buf[20];
    int len;
    u32 status = readl(baseptr + REG_STATUS);
     if (status == 0){
        len = snprintf(buf, sizeof(buf), "IDLE\n");}
    else if (status == 1){
        len = snprintf(buf, sizeof(buf), "READY\n");}
    else{
    len = snprintf(buf, sizeof(buf), "UNKNOWN\n");}
    if (copy_to_user(ubuf, buf, len))
        {
            return -EFAULT;
            }

    *offset = len;
    return len;
}
static struct file_operations a1_ops = { .write = a1_write };
static struct file_operations a2_ops = { .write = a2_write };
static struct file_operations ct_ops = { .write = ct_write };
static struct file_operations re_ops = { .read  = re_read  };
static struct file_operations st_ops = { .read  = st_read  };
static int __init my_init(void)
{
    
    printk(KERN_INFO "Init my module!\n");
    parent = proc_mkdir("sykom", NULL);
    if (parent != NULL)
    {
        ent_a1 = proc_create(PROC_ARG1,0220,parent, &a1_ops);
        ent_a2 = proc_create(PROC_ARG2,0220,parent, &a2_ops);
        ent_re = proc_create(PROC_RES,0440,parent, &re_ops);
        ent_st = proc_create(PROC_STAT,0440,parent, &st_ops);
        ent_ct = proc_create(PROC_CTRL,0220,parent, &ct_ops);

        if (ent_a1 == NULL || ent_a2 == NULL || ent_re == NULL || ent_st == NULL || ent_ct == NULL)
        {
            proc_remove(ent_a1);
            proc_remove(ent_a2);
            proc_remove(ent_re);
            proc_remove(ent_st);
            proc_remove(ent_ct);
            remove_proc_entry("sykom", NULL);
            return -ENOMEM;
        }
        baseptr = ioremap(SYKT_GPIO_BASE_ADDR, SYKT_GPIO_SIZE);
        if (baseptr == NULL)
        {
            proc_remove(ent_a1);
            proc_remove(ent_a2);
            proc_remove(ent_re);
            proc_remove(ent_st);
            proc_remove(ent_ct);
            remove_proc_entry("sykom", NULL);
            return -ENOMEM;
        }
    }
    else
    {
        return -ENOMEM;
    }
    return 0;
}

static void __exit my_exit(void)
{
    printk(KERN_INFO "Cleanup my module.\n");
    proc_remove(ent_a1);
    proc_remove(ent_a2);
    proc_remove(ent_re);
    proc_remove(ent_st);
    proc_remove(ent_ct);
    remove_proc_entry("sykom", NULL);
    writel(SYKT_EXIT | (SYKT_EXIT_CODE << 16), baseptr);
    iounmap(baseptr);
}

module_init(my_init);
module_exit(my_exit);

MODULE_INFO(intree, "Y");
MODULE_LICENSE("GPL");
MODULE_AUTHOR("Maciej Krupa");
MODULE_DESCRIPTION("PROCFS kernel module prepared for SYKOM project");


