# 1) Запусти ssh-agent и добавь ключ
eval "$(ssh-agent -s)"
ssh-add -l                 # посмотреть, видит ли агент ключи
ssh-add ~/.ssh/id_rsa      # если не видит — добавь твой ключ

# 2) Скопируй публичный ключ и добавь на GitHub:
cat ~/.ssh/id_rsa.pub
# GitHub → Settings → SSH and GPG keys → New SSH key → вставь → Save

# 3) Проверь SSH-соединение (ИМЕННО так)
ssh -T git@github.com
# должно ответить примерно: "Hi aneova! You've successfully authenticated, but GitHub does not provide shell access."

# 4) Убедись, что remote правильный и по SSH
git remote -v
git remote set-url origin git@github.com:aneova/TIGER_SOFT.git

# 5) Пуш
git push -u origin main
