# Tiny StarCoder Python — local C++ benchmark

- Backend: llama.cpp CPU, deterministic greedy decoding
- Model file: 103.4 MB
- Model load: 62.6 ms
- Peak working set: 150.6 MB
- Threads: 6

## function

First token: 71.7 ms; speed: 155.2 token/s; generated: 48.

```python
    return None

    def _parse_n(self, expression: exp.Expr) -> str:
        if expression.args.get("return_value
```

## list

First token: 42.7 ms; speed: 169.8 token/s; generated: 48.

```python
uppercase(squares, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
```

## exception

First token: 59.7 ms; speed: 144.2 token/s; generated: 48.

```python
__pydantic_core_attr__:
        return a / b
    except __pydantic_core_attr__:
        return a / b
```

## russian_comment

First token: 60.8 ms; speed: 142.7 token/s; generated: 48.

```python
    return nullptr


@app.get("/items/{item_id}")
async def read_item(item_id: str):
    return it
```

## russian_comment_only

First token: 26.2 ms; speed: 183.1 token/s; generated: 48.

```python
        ///
        /// [`try_recv`]: crate::runtime::try_recv
        /// [`t
```

## string

First token: 40.5 ms; speed: 182.9 token/s; generated: 48.

```python
**FastAPI**'


def test_fastapi_schema():
    class TestClass:
        def __init__(self, *args
```

## fim

First token: 53.5 ms; speed: 169.8 token/s; generated: 48.

```python

                                                                                              
```

## Сводка

Первый токен: 26.2–71.7 мс. Пиковая память процесса: 150.6 МБ. Оцените корректность продолжений выше перед интеграцией модели.

## Оценка для EduCode

По ресурсам модель отличная: Q8 занимает 103.4 МБ, процесс — 150.6 МБ, генерация — 142–183 токена/с. По качеству не подходит: все основные продолжения неверные или не связаны с запросом, русский комментарий проигнорирован, FIM вернул пробелы. Проверка оригинальных FP32-весов через Transformers дала такие же ошибки, поэтому причина не в GGUF-конвертации. Итог: не интегрировать.
