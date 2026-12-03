from math import log2


def shannon_entropy(counts):
    total = sum(counts.values())

    if total == 0:
        return 0.0

    result = 0.0

    for count in counts.values():
        probability = count / total
        result -= probability * log2(probability)

    return result


def repeat_message(message, repetitions):
    messages = []

    for index in range(repetitions):
        messages.append(message)

    return messages


def main():
    phrase = "information source entropy"

    repeated = repeat_message(phrase, 3)

    frequencies = {
        "A": 5,
        "B": 3,
        "C": 2
    }

    value = shannon_entropy(frequencies)

    print("Messages:", repeated)
    print("Entropy:", round(value, 4))


if __name__ == "__main__":
    main()