"""
Generate random train test cases.
Use: Python3 testcases_generator.py  <number of trains> > train_test.txt

You can name train_test.txt with whatever 
you want the name of the input file to be. 
"""
import random
import sys

DIRECTIONS = "eEwW"
MIN_TIME = 0
MAX_TIME = 20


def main():
    if len(sys.argv) != 2:
        sys.exit(f"usage: {sys.argv[0]} <number_of_trains>")

    try:
        n = int(sys.argv[1])
    except ValueError:
        sys.exit("number of trains must be an integer")

    if n < 0:
        sys.exit("number of trains must be non-negative")

    for _ in range(n):
        direction = random.choice(DIRECTIONS)
        load_time = random.randint(MIN_TIME, MAX_TIME)
        cross_time = random.randint(MIN_TIME, MAX_TIME)
        print(f"{direction} {load_time} {cross_time}")


if __name__ == "__main__":
    main()
