# Tiny StarCoder Python — local C++ benchmark

- Backend: llama.cpp CPU, deterministic greedy decoding
- Model file: 506.5 MB
- Model load: 125.0 ms
- Peak working set: 592.0 MB
- Threads: 6

## function

First token: 140.9 ms; speed: 42.9 token/s; generated: 48.

```python

    if n == 0:
        return 0
    elif n == 1:
        return 1
    else:
        return fibonacci(n-1) + fibonacci(n-2)

def lucas(n):
    """
```

## list

First token: 156.0 ms; speed: 34.8 token/s; generated: 19.

```python
0
for number in numbers:
    squares += number ** 2
print(squares)
```

## exception

First token: 172.9 ms; speed: 34.4 token/s; generated: 22.

```python
 ZeroDivisionError:
        return "Cannot divide by zero"
    except TypeError:
        return "Invalid input"
```

## russian_comment

First token: 174.0 ms; speed: 39.8 token/s; generated: 48.

```python

    sum = 0
    for i in numbers:
        if i % 2 == 0:
            sum += i
    return sum

print(sum_even([1, 2, 3, 4, 
```

## russian_comment_only

First token: 110.5 ms; speed: 42.5 token/s; generated: 48.

```python
while True:
    try:
        num = int(input("Введите число: "))
        if num < 0:
            print("Вы ввели отрицательное число. Повторите ввод.")
        else:
            break
```

## string

First token: 106.0 ms; speed: 29.0 token/s; generated: 8.

```python
 {name}!'

print(message)
```

## fim

First token: 183.1 ms; speed: 34.5 token/s; generated: 25.

```python
if value < low:
        return low
    elif value > high:
        return high
    else:
        return value
```

## Сводка

Первый токен: 106.0–183.1 мс. Пиковая память процесса: 592.0 МБ. Оцените корректность продолжений выше перед интеграцией модели.

## Оценка для EduCode

Качество заметно выше Tiny StarCoder: корректно продолжены Fibonacci, обработка исключений, русский комментарий, строка и FIM-вставка. Тест списка дал рабочий Python, но изменил смысл — вычислил сумму квадратов вместо списка. Русский код получился осмысленным.

Q8_0 не подходит под лимит EduCode: один процесс модели занял 592 МБ, ещё до запуска интерфейса IDE. Задержка 106–183 мс приемлема, но примерно вдвое выше Tiny StarCoder. Итог: модель перспективна по качеству, однако именно Q8-вариант встраивать нельзя; если продолжать исследование, следующим кандидатом должен быть Q4_K_M или меньшая модель с отдельным ленивым процессом.
