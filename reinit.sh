# 1) Сохраним URL удалённого репо
URL="$(git remote get-url origin)"; echo "$URL"

# 2) Создадим .gitignore, чтобы .root и сборочные файлы не попали снова
cat > .gitignore <<'EOF'
# ROOT data
*.root

# ROOT dictionaries/PCM
*.pcm
dict.cxx
*_rdict.pcm

# Build artifacts
*.o
*.so
*.a
*.d
app

# Misc
.build/
build/
cmake-build-*/
*.swp
*.tmp
.DS_Store
EOF

# 3) Полностью переинициализируем репозиторий (история будет с нуля)
rm -rf .git
git init

# 4) Добавим файлы (без .root — его игнорируем)
git add .
git commit -m "Initial clean commit (no large ROOT files)"

# 5) Подключим origin и запушим
git branch -M main
git remote add origin "$URL"
git push -u origin main
