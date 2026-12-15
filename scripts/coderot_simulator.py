import sys
import random

def corrupt_file(filename, corruption_rate):
    try:
        with open(filename, 'r') as file:
            lines = file.readlines()
    except FileNotFoundError:
        print(f"File '{filename}' not found.")
        sys.exit(1)

    num_lines = len(lines)
    corruption_count = int(num_lines * corruption_rate / 100)

    if corruption_count == 0:
        print(f"No corruption needed for {filename}.")
        sys.exit(0)

    with open(filename, 'w') as file:
        for i in range(num_lines):
            if random.random() < corruption_rate / 100:
                lines[i] = lines[i].strip() + ' CORRUPTED LINE \n'
            file.write(lines[i])

def main():
    if len(sys.argv) != 3:
        print("Usage: python3 corrupt.py <filename> <corruption_rate>")
        sys.exit(1)

    filename = sys.argv[1]
    corruption_rate = sys.argv[2]

    try:
        corruption_rate = float(corruption_rate) / 100
    except ValueError:
        print("Invalid corruption rate. Please use a number.")
        sys.exit(1)

    if corruption_rate < 0 or corruption_rate > 1:
        print("Corruption rate must be between 0 and 1.")
        sys.exit(1)

    corrupt_file(filename, corruption_rate)

if __name__ == "__main__":
    main()
