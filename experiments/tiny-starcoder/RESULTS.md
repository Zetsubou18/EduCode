# Tiny StarCoder Python — local C++ benchmark

- Backend: llama.cpp CPU, deterministic greedy decoding
- Model file: 186.1 MB
- Model load: 47.5 ms
- Peak working set: 199.8 MB
- Threads: 6

## function

First token: 69.6 ms; speed: 53.8 token/s; generated: 48.

```python

#    if n == 0:
#        return 0
#    elif n == 1:
#        return 1
#    else:
#        return fibonacci(n-1) + fib
```

## list

First token: 60.4 ms; speed: 55.0 token/s; generated: 48.

```python
3

# Create a list of all the numbers from 1 to 1000
numbers = [1, 2, 3, 4, 5]

# Create a list of all the squares
```

## exception

First token: 57.9 ms; speed: 55.5 token/s; generated: 48.

```python
 ZeroDivisionError:
        return 0


def safe_divide_by_zero(a, b):
    try:
        return a / b
    except ZeroDivisionError:
        return 0


def safe_divide_
```

## russian_comment

First token: 86.8 ms; speed: 53.6 token/s; generated: 48.

```python
 return sum(numbers)

# Функция возвращает сумму всех четных чисел в списке
def sum_odd(numbers):
     return sum(numbers)

# �
```

## russian_comment_only

First token: 60.7 ms; speed: 55.4 token/s; generated: 48.

```python
# и состояние суммы введенных данных.
#
# Проверяем, что пользователь ввел положительное число
# и состояние
```

## string

First token: 46.1 ms; speed: 46.9 token/s; generated: 10.

```python
 {name}!'
print(message)
```

## fim

First token: 77.0 ms; speed: 42.1 token/s; generated: 11.

```python
return max(low, min(high, value))
```

## Вывод

Задержка подходит для inline completion: 46.1–86.8 мс до первого токена. Память отдельного процесса — около 199.8 МБ. FIM и короткие продолжения получились удачными, но обычная генерация функций нестабильна, а русский текст слабый. В текущем качестве модель нельзя встраивать в EduCode по умолчанию.

ONNX Runtime GenAI Model Builder не поддерживает GPTBigCode/StarCoder, поэтому исполняемый C++-тест сделан через llama.cpp Q8_0. Модель в IDE не добавлялась.
