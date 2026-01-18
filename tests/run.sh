#!/bin/bash
# test_docker.sh - Работает в Docker
echo "🐳 Docker тест прокси"

# Запускаем прокси
./build/AsyncHttpProxy 8088 &
PROXY_PID=$!
sleep 3

# Тест 1: Ответ 4096 байт
echo "Тест 1: 4096 байт"
timeout 3 python3 -c 'print("HTTP/1.1 200 OK\r\nContent-Length: 4096\r\n\r\n" + "A"*4096, end="")' | nc -l 127.0.0.1 -p 9999 &
sleep 1
wget -e use_proxy=yes -e http_proxy=127.0.0.1:8088 http://127.0.0.1:9999/ -O test1.html -q
SIZE1=$(wc -c < test1.html 2>/dev/null || echo 0)
echo "   $SIZE1 байт"

# Тест 2: Ответ без Content-Length
echo "Тест 2: Без Content-Length"
timeout 3 echo -e "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n\r\n" | nc -l 127.0.0.1 -p 9999 &
sleep 1
wget -e use_proxy=yes -e http_proxy=127.0.0.1:8088 http://127.0.0.1:9999/ -O test2.html -q
SIZE1=$(wc -c < test2.html 2>/dev/null || echo 0)

# Тест 3: Запрос без хоста
echo "Тест 3: Пустой ответ"
timeout 3 echo -e "HTTP/1.1 200 OK\r\n\r\n\r\n" | nc -l 127.0.0.1 -p 9999 &
sleep 1
wget -e use_proxy=yes -e http_proxy=127.0.0.1:8088 http://127.0.0.1:9999/ -O test3.html -q
SIZE1=$(wc -c < test3.html 2>/dev/null || echo 0)

# Убираем
kill $PROXY_PID 2>/dev/null
echo "Готово"