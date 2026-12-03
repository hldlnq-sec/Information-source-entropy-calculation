import math
import tokenize
import sys

from collections import Counter
from pathlib import Path


def entropy(counts):
    total = sum(counts.values())

    if total == 0:
        return 0.0

    result = 0.0

    for count in counts.values():
        probability = count / total
        result -= probability * math.log2(probability)

    return result


def block_entropy(sequence, order):
    if order < 1 or order > len(sequence):
        return 0.0

    blocks = Counter(
        tuple(sequence[i:i + order])
        for i in range(len(sequence) - order + 1)
    )

    return entropy(blocks)


def conditional_entropy(sequence, order=1):
    if order < 1 or len(sequence) <= order:
        return 0.0

    contexts = {}

    total = len(sequence) - order

    for i in range(order, len(sequence)):
        context = tuple(sequence[i - order:i])

        next_symbol = sequence[i]

        if context not in contexts:
            contexts[context] = Counter()

        contexts[context][next_symbol] += 1

    result = 0.0

    for counts in contexts.values():
        context_total = sum(counts.values())

        for count in counts.values():
            probability = count / total
            conditional_probability = count / context_total

            result -= probability * math.log2(
                conditional_probability
            )

    return result


def token_type(token):
    if token.type == tokenize.NAME:
        return "IDENTIFIER"

    if token.type == tokenize.NUMBER:
        return "NUMBER"

    if token.type == tokenize.STRING:
        return "STRING"

    if token.type == tokenize.OP:

        punctuation = {
            "(", ")", "[", "]",
            "{", "}", ",", ":",
            ";", "."
        }

        if token.string in punctuation:
            return "PUNCTUATION"

        return "OPERATOR"

    if token.type in (tokenize.NEWLINE, tokenize.NL):
        return "NEWLINE"

    if token.type == tokenize.INDENT:
        return "INDENT"

    if token.type == tokenize.DEDENT:
        return "DEDENT"

    return None


def analyze_file(path):
    raw_data = path.read_bytes()

    byte_counts = Counter(raw_data)

    print("\nФайл:", path)
    print("Размер:", len(raw_data), "байт")

    print(
        "Байтовая энтропия:",
        round(entropy(byte_counts), 8),
        "бит/байт"
    )

    if path.suffix.lower() != ".py":
        return

    with tokenize.open(path) as file:
        source = file.read()

    tokens = tokenize.generate_tokens(
        iter(source.splitlines(keepends=True)).__next__
    )

    sequence = [
        token_type(token)
        for token in tokens
    ]

    sequence = [
        item for item in sequence
        if item is not None
    ]

    counts = Counter(sequence)

    print("\nКоличество токенов:", len(sequence))

    print(
        "Энтропия типов токенов:",
        round(entropy(counts), 8)
    )

    print(
        "Блочная энтропия H2:",
        round(block_entropy(sequence, 2), 8)
    )

    print(
        "Блочная энтропия H3:",
        round(block_entropy(sequence, 3), 8)
    )

    print(
        "Условная энтропия H(X | X предыдущий):",
        round(conditional_entropy(sequence, 1), 8)
    )

    print("\nЧастоты типов токенов:")

    for name, count in counts.items():
        print(f"{name}: {count}")


def main():
    if len(sys.argv) != 2:
        print(
            "Использование: "
            "python entropy_reference.py <путь_к_файлу>"
        )
        return

    path = Path(sys.argv[1])

    if not path.is_file():
        print("Файл не найден:", path)
        return

    analyze_file(path)


if __name__ == "__main__":
    main()