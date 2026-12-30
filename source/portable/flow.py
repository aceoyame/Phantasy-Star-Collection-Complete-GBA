"""What both translators (z80/ and m68000/) need: grouping blocks into functions and finding loops."""


def connected(blocks, successors):
    """Groups of blocks that jump to each other.  Each group is sorted, and so is the list."""
    leader = {block: block for block in blocks}

    def find(block):
        while leader[block] != block:
            leader[block] = leader[leader[block]]
            block = leader[block]
        return block

    for block in blocks:
        for target in successors[block]:
            leader[find(target)] = find(block)
    groups = {}
    for block in blocks:
        groups.setdefault(find(block), []).append(block)
    return sorted(sorted(group) for group in groups.values())


def loop_heads(groups, successors, entries):
    """The blocks at which a jump closes a loop."""
    heads = set()
    for group in groups:
        state = {}                                        # 1 = on the way from the root to here, 2 = done
        for root in [block for block in group if block in entries] + group:
            if root in state:
                continue
            state[root] = 1
            stack = [(root, iter(successors[root]))]
            while stack:
                block, ways = stack[-1]
                for target in ways:
                    if target not in state:
                        state[target] = 1
                        stack.append((target, iter(successors[target])))
                        break
                    if state[target] == 1:
                        heads.add(target)
                else:
                    state[block] = 2
                    stack.pop()
    return heads


def c_table(name, values):
    """The lines of a constant table in C."""
    return [f"static const {name} = {{",
            *("    " + ", ".join(values[at:at + 16]) + "," for at in range(0, len(values), 16)), "};"]


def read_file(path):
    with open(path, "rb") as binary_file:
        return binary_file.read()
