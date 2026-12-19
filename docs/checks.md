# Справочник проверок

Все проверки, которые выполняет cslint, с примерами кода, выводом и
известными ограничениями. Список с текущими настройками по умолчанию
показывает `cslint --list-checks`.

Каждую проверку можно выключить флагом `-Wno-<имя>` или включить флагом
`-W<имя>`; `-Wall` включает все. Например:

```sh
cslint -Wno-dead-store -Wunused-parameter file.c
```

| Проверка | Анализ | По умолчанию |
|----------|--------|:------------:|
| [`uninitialized`](#uninitialized-и-maybe-uninitialized) | must-init, may-init (прямые) | вкл. |
| [`maybe-uninitialized`](#uninitialized-и-maybe-uninitialized) | must-init, may-init (прямые) | вкл. |
| [`unreachable-code`](#unreachable-code) | обход CFG | вкл. |
| [`return-type`](#return-type) | обход CFG | вкл. |
| [`dead-store`](#dead-store) | живость (обратный) | вкл. |
| [`unused-variable`](#unused-variable-unused-but-set-variable-unused-parameter) | подсчёт чтений/записей | вкл. |
| [`unused-but-set-variable`](#unused-variable-unused-but-set-variable-unused-parameter) | подсчёт чтений/записей | вкл. |
| [`unused-parameter`](#unused-variable-unused-but-set-variable-unused-parameter) | подсчёт чтений/записей | выкл. |
| [`constant-condition`](#constant-condition-и-infinite-loop) | вычисление констант | вкл. |
| [`infinite-loop`](#constant-condition-и-infinite-loop) | вычисление констант | вкл. |
| [`leak`](#leak) | ресурсы (прямой) | вкл. |
| [`double-free`](#double-free) | ресурсы (прямой) | вкл. |
| [`use-after-free`](#use-after-free) | ресурсы (прямой) | вкл. |
| [`mismatched-dealloc`](#mismatched-dealloc) | ресурсы (прямой) | вкл. |

---

## `uninitialized` и `maybe-uninitialized`

Чтение локальной переменной, которой не было присвоено значение.

```c
int f(int c)
{
    int x;
    if (c)
        x = 1;
    return x;          /* при c == 0 значение x не определено */
}

int g(void)
{
    int y;
    return y;          /* значение y не определено всегда */
}
```

```
a.c:9:5: warning: 'x' may be used uninitialized [-Wmaybe-uninitialized]
    9 |     return x;
      |     ^
a.c:6:9: note: 'x' was declared here
a.c:15:5: warning: 'y' is used uninitialized [-Wuninitialized]
a.c:14:9: note: 'y' was declared here
```

**Как работает.** Два прямых анализа: must-init (переменная
инициализирована на всех путях, слияние — пересечение) и may-init (хотя
бы на одном пути, слияние — объединение). Если переменной нет ни в одном
множестве — `is used uninitialized`, если только в may-init —
`may be used uninitialized`. Одна переменная — одно предупреждение, в
самом раннем по тексту месте.

**Не проверяются:** параметры, глобальные и статические переменные (у них
есть значение с начала выполнения) и переменные, адрес которых берётся
где-либо в функции (`&x`): значение может быть записано через указатель,
например `scanf("%d", &x)`. `(void)x;` не считается чтением.

**Ограничения.**

- Анализ не знает, сколько раз выполнится цикл. Код
  `for (i = 0; i < 3; i++) x = i; return x;` даст `maybe-uninitialized`.
- Для массивов и структур выдаётся только `uninitialized` (ни одной записи
  ни на одном пути): запись любого элемента считается инициализацией, а
  частичная инициализация в цикле — нормальная практика.

---

## `unreachable-code`

Код, до которого не может дойти выполнение.

```c
int h(int x)
{
    return x;
    x++;               /* никогда не выполняется */
}
```

```
a.c:21:5: warning: code will never be executed [-Wunreachable-code]
```

Также находится код после `break`, `continue`, вызова `exit()`/`abort()`,
после бесконечного цикла без `break` и после `if`/`else`, обе ветки которого
заканчиваются `return`.

**Как работает.** Обход графа потока управления от блока `entry`.
Недостижимые блоки объединяются в регионы, о каждом регионе сообщается
один раз.

**Не сообщается:** о теле `if (0)` и ветках других константных условий
(о них сообщает `constant-condition`) и об одиночном `break;` сразу после
`return` — распространённом стиле в `switch`.

---

## `return-type`

Функция, возвращающая значение, может завершиться без `return`, или
`return` без значения стоит в функции, которая должна вернуть значение.

```c
int sign(int x)
{
    if (x > 0)
        return 1;
    if (x < 0)
        return -1;
}                      /* при x == 0 результат не определён */
```

```
a.c:30:1: warning: control reaches end of non-void function 'sign' [-Wreturn-type]
```

**Как работает.** Понижение завершает путь, дошедший до закрывающей
скобки, неявным `return`. Если такой `return` достижим в функции не-`void`
— это ошибка. Функция `main` исключена: по стандарту C99 она неявно
возвращает 0. Функция, которая заканчивается бесконечным циклом или
`exit()`, не получает предупреждения.

---

## `dead-store`

Значение, присвоенное переменной, никогда не читается: оно перезаписывается
или функция заканчивается раньше.

```c
int ds(int n)
{
    int r = n * 2;     /* это значение сразу перезаписывается */
    r = n * 3;
    return r;
}
```

```
a.c:34:9: warning: 'r' is initialized with a value that is never used [-Wdead-store]
```

**Как работает.** Обратный анализ живости. Присваивание переменной,
которая не жива сразу после него, — мёртвое.

**Не сообщается:**

- об инициализации константой: `int r = 0; r = compute();` — защитная
  инициализация;
- о статических и глобальных переменных, массивах и структурах;
- о переменных, чей адрес берётся;
- о локальных переменных, которые вообще ни разу не читаются — для них
  выдаётся одно предупреждение `unused-but-set-variable`.

Параметры проверяются: присваивание параметру, который потом не читается,
— тоже мёртвое присваивание.

---

## `unused-variable`, `unused-but-set-variable`, `unused-parameter`

```c
void unused(int p)
{
    int a;             /* не используется совсем */
    int b;             /* присваивается, но не читается */
    b = 2;
}
```

```
a.c:39:17: warning: unused parameter 'p' [-Wunused-parameter]
a.c:41:9: warning: unused variable 'a' [-Wunused-variable]
a.c:42:9: warning: variable 'b' set but not used [-Wunused-but-set-variable]
```

**Как работает.** Подсчёт чтений и записей каждой переменной во всей
функции, включая недостижимый код (как это делают компиляторы). Чтением
считаются также взятие адреса `&x` и `(void)x;`.

`unused-parameter` по умолчанию выключена: неиспользуемые параметры часто
обязательны (обработчики, функции обратного вызова, `main(int argc, ...)`).
Включается флагом `-Wunused-parameter` или `-Wall`; заглушить
предупреждение для конкретного параметра можно строкой `(void)p;`.

---

## `constant-condition` и `infinite-loop`

Условие, значение которого известно до запуска программы.

```c
void cc(int x)
{
    if (0)             /* ветка никогда не выполняется */
        x++;
    while (1)          /* выхода из цикла нет */
        x++;
}
```

```
a.c:48:9: warning: condition is always false [-Wconstant-condition]
a.c:50:12: warning: infinite loop: the condition is always true and the loop has no break, return or exit [-Winfinite-loop]
```

Константами считаются целочисленные литералы, символы, значения `enum`,
`NULL`, `true`/`false` и выражения из них: `if (DEBUG && 0)`,
`while (MODE == 2)` при `enum { MODE = 1 }`.

| Конструкция                        | Предупреждение        |
|------------------------------------|-----------------------|
| `if (0)`, `if (1)`                 | `constant-condition`  |
| `while (0)`, `for (; 0; )`         | `constant-condition` (тело не выполнится) |
| `while (1)`, `for (;;)`, `do { } while (1)` без `break`, `return`, `exit()` | `infinite-loop` |
| `while (1) { ... break; ... }`     | нет (идиома)          |
| `do { ... } while (0)`             | нет (идиома)          |

`sizeof(...)` намеренно не считается константой для этой проверки:
`if (sizeof(long) == 8)` — законная проверка платформы.

---

## `leak`

Память (`malloc`, `calloc`, `realloc`, `strdup`, ...) или файл (`fopen`,
`fdopen`, `tmpfile`, ...), которые на каком-то пути не освобождаются.

```c
int leak(int fail)
{
    char *buf = malloc(64);
    if (buf == NULL)
        return -1;     /* здесь утечки нет: malloc не удался */
    if (fail)
        return 1;      /* утечка: buf не освобождён */
    free(buf);
    return 0;
}
```

```
a.c:60:9: warning: memory allocated into 'buf' is leaked when returning here [-Wleak]
   60 |         return 1;
      |         ^
a.c:56:11: note: allocated here by 'malloc'
```

Сообщения бывают двух видов: `is leaked` (на этом `return` ресурс точно не
освобождён) и `may be leaked` (освобождён не на всех путях, ведущих сюда).
Отдельно сообщается о результате выделения, который никуда не сохранён:
`malloc(16);` — `result of 'malloc' is ignored`.

**Как работает.** Прямой may-анализ ресурсов: каждый вызов выделяющей
функции — ресурс; отслеживается, какие переменные могут на него указывать
и в каком он состоянии (выделен, освобождён, «ушёл» из функции). Проверка
`if (p == NULL)` / `if (!p)` уточняет факт на соответствующем ребре.

**Владение уходит из функции** (утечки нет), если указатель:

- возвращается: `return p;`
- записывается в память или глобальную переменную: `node->data = p;`,
  `items[i] = p;`, `global = p;`
- передаётся неизвестной функции, включая функции самой программы:
  `list_push(list, p);`
- передаётся по адресу: `init(&p);`

Функции стандартной библиотеки, которые только читают через указатель
(`strlen`, `memcpy`, `printf`, `fgets`, ...), владение не забирают.

**Ограничения.**

- Нечувствительность к путям: корреляция условий не учитывается.
- Выделения в цикле, где указатель перезаписывается на каждой итерации,
  объединяются в один ресурс; утечка на предыдущей итерации не видна.
- Утечка внутри вызванной функции не видна (анализ внутрипроцедурный).

---

## `double-free`

Повторное освобождение памяти или повторное закрытие файла.

```c
void df(void)
{
    char *p = malloc(8);
    free(p);
    free(p);           /* второй free */
}
```

```
a.c:69:5: warning: 'p' is freed twice [-Wdouble-free]
a.c:67:11: note: allocated here by 'malloc'
```

Для файлов сообщение выглядит как `'f' is closed twice`. Если повторное
освобождение возможно только на части путей — `may be freed twice`.

`free(NULL)` и освобождение после повторного присваивания
(`free(p); p = malloc(16); free(p);`) ошибками не считаются.

---

## `use-after-free`

Использование указателя на уже освобождённую память или закрытый файл:
разыменование `*p`, `p->field`, `p[i]` или передача в функцию.

```c
int uaf(void)
{
    int *p = malloc(sizeof *p);
    if (!p)
        return 0;
    free(p);
    return *p;         /* чтение освобождённой памяти */
}
```

```
a.c:78:12: warning: 'p' is used after it was freed [-Wuse-after-free]
a.c:74:10: note: allocated here by 'malloc'
```

Для каждой переменной выдаётся одно предупреждение. Сравнение указателя
(`p == NULL`) и присваивание (`p = NULL`) использованием не считаются.
Классический обход списка

```c
while (head) {
    struct node *next = head->next;
    free(head);
    head = next;
}
```

ложного срабатывания не даёт: `head` перезаписывается до следующего
использования.

---

## `mismatched-dealloc`

Ресурс освобождается не той функцией: `free()` для `FILE *` из `fopen()`
или `fclose()` для памяти из `malloc()`.

```c
void mm(void)
{
    FILE *f = fopen("a.txt", "r");
    if (f != NULL)
        free(f);       /* нужен fclose */
}
```

```
a.c:85:9: warning: 'f' was obtained from 'fopen' and must be released with 'fclose', not 'free' [-Wmismatched-dealloc]
a.c:83:11: note: obtained here
```
