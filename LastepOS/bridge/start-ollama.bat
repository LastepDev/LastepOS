@echo off
chcp 65001 >nul
rem Bridge + local Ollama (no keys) / Мост + локальная Ollama (без ключей)
set OLLAMA_MODEL=qwen2.5:3b
python bridge.py
pause
