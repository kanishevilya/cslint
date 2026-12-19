# Поддерживаемое подмножество C

cslint анализирует программы на подмножестве C11. Подмножество выбрано так,
чтобы любая программа, которую понимает cslint, была корректной программой
на C и собиралась обычным компилятором (`gcc -std=c11`). Тесты проекта это
проверяют: каждый тестовый файл дополнительно компилируется системным `cc`.

## 1. Препроцессор

Препроцессор **не запускается**.

| Что в программе                   | Как обрабатывается                                       |
|-----------------------------------|----------------------------------------------------------|
| `#include <stdio.h>`              | строка пропускается                                      |
| `#include "list.h"`               | заголовок читается и вставляется на место директивы (один раз на файл); ищется рядом с включающим файлом, затем в каталогах `-I` |
| `#define`, `#ifdef`, `#if`, ...   | строка пропускается (с продолжениями через `\`)          |
| использование макроса `MAX(a, b)` | выглядит как вызов функции `MAX`                         |
| использование константы `SIZE`    | выглядит как обращение к внешней (глобальной) переменной |

Функции, определённые в подключённых заголовках (например,
`static inline`), разбираются, но не проверяются: предупреждения выдаются
только для файла, переданного в командной строке.

Чтобы программы со стандартными заголовками разбирались без самих
заголовков, некоторые имена известны заранее:

| Вид                    | Имена                                                                 |
|------------------------|-----------------------------------------------------------------------|
| типы (`typedef`)       | `size_t`, `ssize_t`, `ptrdiff_t`, `intptr_t`, `uintptr_t`, `off_t`, `time_t`, `clock_t`, `int8_t` … `uint64_t`, `bool`, `wchar_t`, `FILE` |
| константы              | `NULL` (0), `true` (1), `false` (0)                                    |
| функции стандартной библиотеки | поведение `malloc`, `free`, `fopen`, `exit`, `strcpy` и других описано в `src/ir/libc.c` (см. раздел 6) |

## 2. Типы

| Поддерживается                                   | Пример                                  |
|--------------------------------------------------|-----------------------------------------|
| целые типы и спецификаторы                       | `unsigned long long`, `signed char`, `short` |
| вещественные типы                                | `float`, `double` (`long double` ≈ `double`) |
| `_Bool`, `void`                                  |                                         |
| квалификаторы `const`, `volatile`, `restrict`    | `const char *const p`                   |
| классы памяти `static`, `extern`, `auto`, `register`, `typedef` |                          |
| `inline`, `_Noreturn`                            | принимаются и игнорируются              |
| указатели любой вложенности                      | `char **argv`                           |
| массивы, многомерные массивы, массивы без размера | `int m[2][3]`, `int a[] = {1, 2}`       |
| указатели на функции и другие деклараторы в скобках | `int (*cmp)(const void *, const void *)`, `char (*rows)[8]` |
| `struct` и `union`, в том числе вложенные и анонимные | `union { int i; float f; };`         |
| битовые поля                                     | `unsigned flag : 1;` (ширина игнорируется) |
| `enum` с явными значениями                       | `enum { A, B = 5, C }`                  |
| `typedef` на любом уровне                        | `typedef struct node Node;`             |
| функции с переменным числом аргументов           | `int log(const char *fmt, ...);`        |

## 3. Выражения

Все операторы C с правильными приоритетами и ассоциативностью:

| Приоритет (сверху — слабее) | Операторы                               |
|-----------------------------|-----------------------------------------|
| 1                           | `,`                                     |
| 2                           | `=` `+=` `-=` `*=` `/=` `%=` `<<=` `>>=` `&=` `^=` `\|=` (правоассоциативные) |
| 3                           | `?:`                                    |
| 4                           | `\|\|`                                  |
| 5                           | `&&`                                    |
| 6                           | `\|`                                    |
| 7                           | `^`                                     |
| 8                           | `&`                                     |
| 9                           | `==` `!=`                               |
| 10                          | `<` `>` `<=` `>=`                       |
| 11                          | `<<` `>>`                               |
| 12                          | `+` `-`                                 |
| 13                          | `*` `/` `%`                             |
| 14                          | приведение `(type)x`                    |
| 15                          | унарные `-` `+` `!` `~` `*` `&` `++` `--`, `sizeof` |
| 16                          | постфиксные `a[i]` `f(x)` `s.f` `p->f` `x++` `x--` |

Литералы: десятичные, восьмеричные (`017`) и шестнадцатеричные (`0x1F`)
целые с суффиксами `u`, `l`, `ll`; вещественные (`3.5e2f`, `.25`);
символьные с escape-последовательностями (`'\n'`, `'\x41'`, `'\0'`);
строковые, включая склейку соседних строк (`"ab" "cd"`).

Инициализаторы: выражения и списки в фигурных скобках любой вложенности,
в том числе с десигнаторами (`{.x = 1, [2] = 5}`; позиция, которую выбирает
десигнатор, для анализа не важна).

## 4. Операторы

`{ ... }`, объявления в любом месте блока, выражение-оператор, `;`, `if` /
`else`, `while`, `do-while`, `for` (с объявлением в инициализаторе),
`switch` с `case` / `default` (включая проваливание и метки внутри
вложенных блоков), `break`, `continue`, `return`.

## 5. Что не поддерживается

| Конструкция                         | Что будет                                   |
|-------------------------------------|---------------------------------------------|
| `goto` и метки                      | ошибка: `'goto' is not supported by cslint` |
| составные литералы `(struct p){1, 2}` | ошибка: `compound literals are not supported` |
| объявления в стиле K&R              | синтаксическая ошибка                       |
| GNU-расширения (`__attribute__`, `asm`, statement expressions) | синтаксическая ошибка |
| `_Generic`, `_Static_assert`, `_Atomic`, `_Thread_local`, VLA-специфика | не поддерживаются |

При первой синтаксической ошибке разбор файла прекращается, cslint
печатает ошибку и завершается с кодом 2.

## 6. Знания о стандартной библиотеке

Заголовки не читаются, поэтому поведение библиотечных функций, важное для
анализа, описано по именам в `src/ir/libc.c`:

| Группа                         | Функции                                   | Значение для анализа |
|--------------------------------|-------------------------------------------|----------------------|
| не возвращают управление       | `exit`, `_Exit`, `abort`, `quick_exit`, `longjmp` | блок заканчивается, путь обрывается |
| выделяют память                | `malloc`, `calloc`, `realloc`, `strdup`, `strndup`, `aligned_alloc` | новый ресурс «память» |
| открывают файлы                | `fopen`, `fdopen`, `freopen`, `tmpfile`   | новый ресурс «файл» |
| освобождают                    | `free` (память), `fclose` (файл)          | ресурс первого аргумента освобождается |
| `realloc`                      |                                           | освобождает первый аргумент, возвращает новый ресурс |
| «одалживают» указатели         | `strlen`, `memcpy`, `printf`, `fgets`, `fread`, ... | читают через указатель, но не забирают владение |
| возвращают первый аргумент     | `strcpy`, `strcat`, `memset`, `memcpy`, `strchr`, `fgets`, ... | результат указывает туда же, куда аргумент |

Любая другая функция (в том числе функции самой программы) считается
неизвестной: указатели, переданные в неё, «уходят» из-под контроля
анализа, и утечки по ним не сообщаются.

## 7. Грамматика

Грамматика в нотации EBNF (`{x}` — ноль или более повторений, `[x]` —
необязательная часть). Она описывает то, что реально разбирает парсер в
`src/frontend/parse_*.c`.

```ebnf
translation-unit  = { external-decl } ;
external-decl     = decl-specifiers ( ";"
                  | declarator compound-stmt                      (* функция *)
                  | init-declarator { "," init-declarator } ";" ) ;

decl-specifiers   = { storage-class | type-qualifier | type-specifier } ;
storage-class     = "typedef" | "extern" | "static" | "auto" | "register"
                  | "inline" | "_Noreturn" ;
type-qualifier    = "const" | "volatile" | "restrict" ;
type-specifier    = "void" | "_Bool" | "char" | "short" | "int" | "long"
                  | "float" | "double" | "signed" | "unsigned"
                  | struct-specifier | enum-specifier | typedef-name ;

struct-specifier  = ( "struct" | "union" ) ( identifier [ struct-body ] | struct-body ) ;
struct-body       = "{" { decl-specifiers [ field { "," field } ] ";" } "}" ;
field             = declarator [ ":" constant-expr ] ;
enum-specifier    = "enum" ( identifier [ enum-body ] | enum-body ) ;
enum-body         = "{" enumerator { "," enumerator } [ "," ] "}" ;
enumerator        = identifier [ "=" constant-expr ] ;

init-declarator   = declarator [ "=" initializer ] ;
declarator        = { "*" { type-qualifier } } direct-declarator ;
direct-declarator = ( identifier | "(" declarator ")" ) { suffix } ;
abstract-declarator = { "*" { type-qualifier } } [ "(" abstract-declarator ")" ] { suffix } ;
suffix            = "[" [ assignment-expr ] "]" | "(" [ params ] ")" ;
params            = "void" | param { "," param } [ "," "..." ] ;
param             = decl-specifiers ( declarator | abstract-declarator ) ;
type-name         = decl-specifiers abstract-declarator ;

initializer       = assignment-expr
                  | "{" [ init-item { "," init-item } [ "," ] ] "}" ;
init-item         = [ designator "=" ] initializer ;
designator        = "." identifier | "[" constant-expr "]" ;

statement         = compound-stmt | expression-stmt | if-stmt | while-stmt
                  | do-stmt | for-stmt | switch-stmt | labeled-stmt
                  | "break" ";" | "continue" ";" | "return" [ expr ] ";" | ";" ;
compound-stmt     = "{" { declaration | statement } "}" ;
declaration       = decl-specifiers [ init-declarator { "," init-declarator } ] ";" ;
expression-stmt   = expr ";" ;
if-stmt           = "if" "(" expr ")" statement [ "else" statement ] ;
while-stmt        = "while" "(" expr ")" statement ;
do-stmt           = "do" statement "while" "(" expr ")" ";" ;
for-stmt          = "for" "(" ( declaration | [ expr ] ";" ) [ expr ] ";" [ expr ] ")" statement ;
switch-stmt       = "switch" "(" expr ")" statement ;
labeled-stmt      = "case" constant-expr ":" statement | "default" ":" statement ;

expr              = assignment-expr { "," assignment-expr } ;
assignment-expr   = conditional-expr [ assign-op assignment-expr ] ;
conditional-expr  = binary-expr [ "?" expr ":" conditional-expr ] ;
binary-expr       = cast-expr { binary-op cast-expr } ;      (* по таблице приоритетов *)
cast-expr         = "(" type-name ")" cast-expr | unary-expr ;
unary-expr        = ( "++" | "--" ) unary-expr
                  | ( "&" | "*" | "+" | "-" | "~" | "!" ) cast-expr
                  | "sizeof" ( "(" type-name ")" | unary-expr )
                  | postfix-expr ;
postfix-expr      = primary { "[" expr "]" | "(" [ args ] ")" | "." identifier
                  | "->" identifier | "++" | "--" } ;
args              = assignment-expr { "," assignment-expr } ;
primary           = identifier | integer | floating | character | string { string }
                  | "(" expr ")" ;
constant-expr     = conditional-expr ;
```

`typedef-name` — идентификатор, ранее объявленный через `typedef` (или
встроенный: `size_t`, `FILE`, ...). Идентификатор считается именем типа,
только если в спецификаторах ещё не встретился другой тип, поэтому
`typedef int T; int T;` разбирается правильно.
