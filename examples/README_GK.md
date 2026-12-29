# Graph key validation

A graph key specifies a rooted pattern. A violation is a pair of different
root entities with matching embeddings of that pattern. The validator
reports each unordered pair once. It does not merge entities. A key with
no embeddings holds because there is no violating pair.

## Validate a key

Run this from the repository root with the built Python module on `PYTHONPATH`:

```python
from desbordante import gk_verification as gk

graph = gk.Graph.from_csv("examples/datasets/gk/simple_graph.csv")
x = gk.Variable(gk.VarKind.ENTITY, "x")
y = gk.Variable(gk.VarKind.ENTITY, "y")
key = gk.GraphKey([gk.PatternTriple(x, "p", y)], {x: "X", y: "Y"}, x)

validator = gk.algorithms.Default()
validator.load_data(gk_graph=graph, gk_key=key)
validator.execute()
assert not validator.holds
assert validator.get_violations() == [("a", "b")]
```

Here, both `a` and `b` have a `p` edge to the same entity `shared`.
An ordinary non-root entity variable requires the same entity ID in
both embeddings. A `WILDCARD` requires the specified type but allows
different IDs. A `VALUE` requires the same value; a `CONSTANT` fixes
the value to its variable name. Each embedding is injective.

## Input and reuse

Use exactly one of `gk_graph` and `gk_graph_path` with `gk_key`.
Build a graph once with `Graph.from_csv(path)` or
`Graph.from_triples(iterable)` and pass it to a new validator for each
key. Calling `load_data()` without arguments reloads the same input.
Read results only after a successful `execute()`.

```csv
subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type
a,X,p,entity,shared,Y
b,X,p,entity,shared,Y
a,X,name,value,"Alex, ""A""",-
```

The header is required. IDs, types, predicates and values are nonempty.
Each entity ID has one type. Use `-` only as the object type of a value,
not as an entity type. Duplicate triples count towards
`input_triple_count` but produce one edge. In Python, omit the type
when constructing a value node.

## Optional stages

```python
validator.execute(use_localization=True, use_pairing_filter=True,
                  use_subgraph_reduction=True)
```

All stages default to off on each execution. Pairing requires localization,
and reduction requires pairing. Localization restricts search to each
root's induced neighborhood. The validator skips building neighborhoods
when traversal already stays within the radius and pairing does not need
them. It skips pairing for a one-triple key unless reduction is requested.

For inspection, use `gk.optimizations.localize(graph, root, radius)`,
`compute_pairing(key, first, second)` and `reduce_subgraphs(pairing)`.
Both pairing inputs must derive from the same graph. A positive
`pairing.can_pair("a", "b")` is necessary but not sufficient for a
violation. The two reduced graphs are specific to those inputs.

See [verifying_gk.py](basic/verifying_gk.py) for all variable kinds,
in-memory input, key serialization and the standalone stages.
