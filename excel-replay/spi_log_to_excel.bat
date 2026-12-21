@echo off
rem Drop an SPI log file on this icon: it writes LOGFILE.xlsx next to the log and opens it.
rem Edit the two paths below.
py -3.12 "C:\path\to\spi_log_to_excel.py" --svo-dir "C:\path\to\svo" --open %1
if errorlevel 1 pause
