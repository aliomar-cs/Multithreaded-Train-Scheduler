mts: mts.c
	gcc -pthread mts.c -o mts

clean:
	rm -f mts

.PHONY: clean