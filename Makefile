# Host-side targets (gcc) for testing; the DOS build is BUILD.BAT (Turbo C 3.0)
assets:
	python3 tools/extract.py /path/to/LAND.SAV .
test:
	cd test && bash difftest.sh keys1.txt
