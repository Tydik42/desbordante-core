import gc
import pathlib
import pickle
import tempfile
import unittest
from collections import namedtuple
from itertools import chain

import desbordante as desb

OptionContainer = namedtuple("OptionContainer", ['path', 'load_options', 'execute_options'])
FailureCaseContainer = namedtuple("FailureCaseContainer", ['path', 'options'])

TABLE_ONLY_CONTAINER = OptionContainer(
    "WDC_satellites.csv", {}, {}
)


def get_common_option_container(execute_options):
    return OptionContainer(
        "WDC_satellites.csv", {}, execute_options
    )


def get_apriori_load_container(load_options):
    return OptionContainer("TestWide.csv", load_options, {})


def check_metric_verifier_failure(dataset, options) -> bool:
    alg = desb.mfd_verification.algorithms.MetricVerifier()
    alg.load_data(table=(dataset, ",", True))
    for opt_name in options:
        alg._set_option(opt_name, options[opt_name])


ALGO_CORRECT_OPTIONS_INFO = [
    (desb.fd.algorithms.Depminer, [TABLE_ONLY_CONTAINER]),
    (desb.fd.algorithms.FUN, [TABLE_ONLY_CONTAINER]),
    (desb.fd.algorithms.FdMine, [TABLE_ONLY_CONTAINER]),
    (desb.fd.algorithms.HyFD, [TABLE_ONLY_CONTAINER]),
    (desb.fd.algorithms.EulerFD, [TABLE_ONLY_CONTAINER]),
    (desb.afd.algorithms.Pyro, [
        get_common_option_container(
            {"seed": 1, "max_lhs": 12, "threads": 5, "error": 0.015}
        ),
    ]),
    (desb.fd.algorithms.DFD, [
        get_common_option_container(
            {
                "threads": 15,
            }
        ),
    ]),
    (desb.fd.algorithms.FastFDs, [
        get_common_option_container({"max_lhs": 12, "threads": 15}),
    ]),
    (desb.afd.algorithms.Tane, [
        get_common_option_container({"max_lhs": 12, "error": 0.015}),
    ]),
    (desb.statistics.algorithms.DataStats, [
        get_common_option_container({"threads": 15}),
    ]),
    (desb.ucc.algorithms.HyUCC, [
        get_common_option_container({"threads": 15}),
    ]),
    (desb.fd.algorithms.EulerFD, [
        get_common_option_container({"custom_random_seed": 102}),
    ]),
    (desb.fd_verification.algorithms.FDVerifier, [
        get_common_option_container(
            {"lhs_indices": [1, 2, 3], "rhs_indices": [1, 2, 3]}
        ),
    ]),
    (desb.ar.algorithms.Apriori, [
        get_apriori_load_container({"input_format": "tabular", "has_tid": True}),
        get_apriori_load_container({"input_format": "tabular", "has_tid": False}),
        get_apriori_load_container(
            {"input_format": "singular", "tid_column_index": 0, "item_column_index": 2}
        ),
        OptionContainer(
            "rules-kaggle-rows.csv",
            {
                "input_format": "singular",
                "tid_column_index": 0,
                "item_column_index": 1,
            },
            {"minconf": 0.00312, "minsup": 0.2321},
        ),
    ]),
    (desb.mfd_verification.algorithms.MetricVerifier, [
        OptionContainer(
            "TestLong.csv",
            {},
            {
                "metric": "euclidean",
                "rhs_indices": [1, 2],
                "parameter": 213.213111,
                "dist_from_null_is_infinity": False,
                "metric_algorithm": "approx",
                "lhs_indices": [0, 1, 2],
            },
        ),
        OptionContainer(
            "WDC_satellites.csv",
            {},
            {
                "metric": "levenshtein",
                "rhs_indices": [1],
                "parameter": 213.213111,
                "dist_from_null_is_infinity": False,
                "metric_algorithm": "approx",
                "lhs_indices": [0, 1, 2],
            },
        ),
        OptionContainer(
            "WDC_satellites.csv",
            {},
            {
                "metric": "cosine",
                "rhs_indices": [1],
                "parameter": 213.213111,
                "dist_from_null_is_infinity": False,
                "q": 123,
                "metric_algorithm": "approx",
                "lhs_indices": [0, 1, 2],
            },
        ),
    ]),
    (desb.pac_verification.algorithms.DomainPACVerifier, [
        OptionContainer(
            "TestLong.csv",
            {
                "column_indices": [0, 1],
                "domain": desb.pac.domains.Parallelepiped(["0", "0"], ["5", "5"], [1, 1.2]),
            },
            {
                "min_epsilon": 0,
                "max_epsilon": 7,
                "min_delta": 0.8,
                "diagonal_threshold": 1e-10,
            },
        ),
        OptionContainer(
            "TestLong.csv",
            {
                "column_indices": [1],
                "domain": desb.pac.domains.CustomDomain(
                    lambda val: int(val[0]) < 7, "[-\\infty, 7]"),
            },
            {
                "max_epsilon": 7,
                "min_delta": 0.8,
            },
        )
    ]),
]

METRIC_VERIFIER_FAILURE_CASES = [
    FailureCaseContainer(
        "WDC_satellites.csv",
        {
            "metric": "euclidean",
            "rhs_indices": [1, 2],
        }
    ),
    
    FailureCaseContainer(
        "TestLong.csv",
        {
            "metric": "euclidean",
            "q": 123,
        }
    ),
    FailureCaseContainer(
        "TestLong.csv",
        {
            "metric": "euclidean",
            "metric_algorithm": "brute",
        }
    ),
    FailureCaseContainer(
        "TestLong.csv",
        {"metric": "levenshtein", "rhs_indices": [1, 2]}
    ),
    FailureCaseContainer("WDC_satellites.csv", {"metric": "levenshtein", "q": 123}),
    FailureCaseContainer(
        "WDC_satellites.csv",
        {
            "metric": "levenshtein",
            "metric_algorithm": "brute",
        }
    ),
    FailureCaseContainer("TestLong.csv", {"metric": "levenshtein", "rhs_indices": [1]}),
    FailureCaseContainer("TestLong.csv", {"rhs_indices": [1]}),
    FailureCaseContainer("WDC_satellites.csv", {"rhs_indices": [1, 2]}),
    FailureCaseContainer("WDC_satellites.csv", {"q": 123}),
    FailureCaseContainer("WDC_satellites.csv", {"metric_algorithm": "approx"}),
]


class TestPythonBindings(unittest.TestCase):
    def _configure_and_verify_no_extras(self, testing_algo, params):
        while option_names := testing_algo._get_needed_options():
            for option_name in option_names:
                testing_algo._set_option(option_name, params.pop(option_name, None))

        self.assertEqual(params, {})

    def _test_correct_option_setting(
        self, algo, path, separator, has_header, options: dict
    ):
        testing_algo = algo()
        self._configure_and_verify_no_extras(
                testing_algo,  {'table': (path, separator, has_header)} | options.load_options)
        testing_algo.load_data()

        self._configure_and_verify_no_extras(testing_algo, options.execute_options)

        algo_option_values = testing_algo.get_opts()
        for name, value in chain(options.execute_options.items(),
                                 options.load_options.items()):
            self.assertEqual(value, algo_option_values[name])

    def test_correct_load(self):
        for algo, option_containers in ALGO_CORRECT_OPTIONS_INFO:
            for option in option_containers:
                with self.subTest(msg=f"testing setting correct options for {algo.__name__}"):
                    self._test_correct_option_setting(
                        algo, option.path, ",", True, option
                    )

    def test_metric_verifier_failure_cases(self):
        for load in METRIC_VERIFIER_FAILURE_CASES:
            with self.subTest(msg=f"metric_verifier_load: {load}"):
                with self.assertRaises(desb.ConfigurationError):
                    check_metric_verifier_failure(load.path, load.options)
                

class TestGkBindings(unittest.TestCase):
    @staticmethod
    def make_graph_and_key():
        entity = desb.gk_verification.NodeKind.ENTITY
        wildcard = desb.gk_verification.VarKind.WILDCARD
        entity_var = desb.gk_verification.VarKind.ENTITY

        x = desb.gk_verification.Variable(entity_var, "x")
        y = desb.gk_verification.Variable(wildcard, "y")
        key = desb.gk_verification.GraphKey(
            [desb.gk_verification.PatternTriple(x, "p", y)],
            {x: "X", y: "Y"},
            x,
        )

        graph = [
            desb.gk_verification.Triple(
                desb.gk_verification.Node(entity, "a", "X"),
                "p",
                desb.gk_verification.Node(entity, "a_target", "Y"),
            ),
            desb.gk_verification.Triple(
                desb.gk_verification.Node(entity, "b", "X"),
                "p",
                desb.gk_verification.Node(entity, "b_target", "Y"),
            ),
        ]
        return graph, key

    @classmethod
    def load_cases(cls):
        graph, key = cls.make_graph_and_key()
        other_key = desb.gk_verification.GraphKey(
            [desb.gk_verification.PatternTriple(key.root, "absent", key.pattern[0].object)],
            key.types, key.root,
        )
        verification = desb.gk_verification
        deduplication = desb.gk_deduplication
        cases = [
            (verification.algorithms.GkValidator,
             {"gk_graph": graph, "gk_key": key},
             {"gk_graph": []}, {"gk_key": other_key}),
            (deduplication.algorithms.GkDeduplicator,
             {"gk_graph": graph, "gk_keys": [key]},
             {"gk_graph": []}, {"gk_keys": []}),
        ]
        if getattr(verification, "compact_validator_available", False):
            cases.append((
                verification.algorithms.CompactGkValidator,
                {"gk_graph": verification.CompactGraph.from_triples(graph), "gk_key": key},
                {"gk_graph": verification.CompactGraph.from_triples([])}, {"gk_key": other_key},
            ))
        if getattr(deduplication, "compact_deduplicator_available", False):
            cases.append((
                deduplication.algorithms.CompactGkDeduplicator,
                {"gk_graph": verification.CompactGraph.from_triples(graph), "gk_keys": [key]},
                {"gk_graph": verification.CompactGraph.from_triples([])}, {"gk_keys": []},
            ))
        return cases

    @staticmethod
    def load_result(algorithm):
        if hasattr(algorithm, "get_violations"):
            return algorithm.holds, algorithm.get_violations()
        return algorithm.get_clusters()

    def test_gk_load_rejects_replacing_configured_input(self):
        for constructor, arguments, graph_change, key_change in self.load_cases():
            reference = constructor()
            reference.load_data(**arguments)
            reference.execute()
            expected = self.load_result(reference)
            for executed in (False, True):
                with self.subTest(algorithm=constructor.__name__, executed=executed):
                    algorithm = constructor()
                    algorithm.load_data(**arguments)
                    if executed:
                        algorithm.execute()
                    for replacement in (graph_change, key_change,
                                        {"gk_graph_path": "unused.csv"},
                                        {**graph_change, **key_change}):
                        with self.assertRaisesRegex(ValueError, "new algorithm instance"):
                            algorithm.load_data(**replacement)
                    algorithm.execute()
                    self.assertEqual(self.load_result(algorithm), expected)
                    algorithm.load_data()
                    self.assertEqual(algorithm._get_needed_options(), {"use_localization"})
                    algorithm.execute()
                    self.assertEqual(self.load_result(algorithm), expected)

            for replacement in (graph_change, key_change):
                fresh = constructor()
                fresh.load_data(**{**arguments, **replacement})
                fresh.execute()
                self.assertNotEqual(self.load_result(fresh), expected)

    def test_gk_load_rejects_unknown_and_execution_arguments(self):
        for constructor, arguments, _, _ in self.load_cases():
            with self.subTest(algorithm=constructor.__name__):
                algorithm = constructor()
                initial_needed = algorithm._get_needed_options()
                wrong_key = "gk_keys" if "gk_key" in arguments else "gk_key"
                for invalid in ({"gk_grap": []}, {"use_localization": True}, {wrong_key: None}):
                    with self.assertRaisesRegex(ValueError, "Unknown GK load_data option"):
                        algorithm.load_data(**{**arguments, **invalid})
                    self.assertEqual(algorithm._get_needed_options(), initial_needed)
                algorithm.load_data(**arguments)
                algorithm.execute()

    def test_gk_validators_reject_unknown_execute_arguments_and_recover(self):
        for constructor, arguments, _, _ in self.load_cases():
            if "gk_key" not in arguments:
                continue
            with self.subTest(algorithm=constructor.__name__):
                algorithm = constructor()
                algorithm.load_data(**arguments)
                for invalid in ({"use_pairing_filte": True}, {"gk_key": arguments["gk_key"]},
                                {"threads": 2}, {"unknown": False}):
                    with self.assertRaisesRegex(ValueError, "Unknown GK execute option"):
                        algorithm.execute(**invalid)
                    algorithm.execute(use_localization=True, use_pairing_filter=True)
                    self.assertFalse(algorithm.holds)
                    self.assertEqual(algorithm.get_violations(), [("a", "b")])

    def test_gk_load_rejects_overwriting_partially_configured_input(self):
        for constructor, arguments, graph_change, _ in self.load_cases():
            with self.subTest(algorithm=constructor.__name__):
                algorithm = constructor()
                algorithm._set_option("gk_graph", arguments["gk_graph"])
                with self.assertRaisesRegex(ValueError, "new algorithm instance"):
                    algorithm.load_data(**{**arguments, **graph_change})
                algorithm.load_data(**{name: value for name, value in arguments.items()
                                       if name != "gk_graph"})
                algorithm.execute()
                reference = constructor()
                reference.load_data(**arguments)
                reference.execute()
                self.assertEqual(self.load_result(algorithm), self.load_result(reference))

    def test_gk_failed_initial_load_keeps_same_source_reload_explicit(self):
        header = ("subject_id,subject_type,predicate,object_kind,"
                  "object_id_or_value,object_type\n")
        csv = header + "a,X,p,entity,a_target,Y\nb,X,p,entity,b_target,Y\n"
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            for constructor, arguments, _, _ in self.load_cases():
                with self.subTest(algorithm=constructor.__name__):
                    path.write_text("invalid CSV\n")
                    algorithm = constructor()
                    key_arguments = {name: value for name, value in arguments.items()
                                     if name != "gk_graph"}
                    with self.assertRaises(RuntimeError):
                        algorithm.load_data(gk_graph_path=path, **key_arguments)
                    with self.assertRaisesRegex(ValueError, "new algorithm instance"):
                        algorithm.load_data(**arguments)
                    with self.assertRaisesRegex(ValueError, "new algorithm instance"):
                        algorithm.load_data(gk_graph_path=path, **key_arguments)
                    path.write_text(csv)
                    algorithm.load_data()
                    algorithm.execute()
                    reference = constructor()
                    reference.load_data(**arguments)
                    reference.execute()
                    self.assertEqual(self.load_result(algorithm), self.load_result(reference))

    def test_gk_model_and_key_data_model(self):
        _, key = self.make_graph_and_key()

        self.assertEqual(key, pickle.loads(pickle.dumps(key)))
        self.assertEqual(len({key, pickle.loads(pickle.dumps(key))}), 1)
        self.assertIn("GraphKey", str(key))
        self.assertEqual(key.root.name, "x")
        self.assertEqual(len(key.pattern), 1)
        self.assertEqual(key.types[key.root], "X")

        y = key.pattern[0].object
        z = desb.gk_verification.Variable(desb.gk_verification.VarKind.WILDCARD, "z")
        reordered = desb.gk_verification.GraphKey(
            [
                desb.gk_verification.PatternTriple(y, "q", z),
                desb.gk_verification.PatternTriple(key.root, "p", y),
            ],
            {key.root: "X", y: "Y", z: "Z"},
            key.root,
        )
        same_semantics = desb.gk_verification.GraphKey(
            list(reversed(reordered.pattern)), reordered.types, reordered.root
        )
        self.assertEqual(reordered, same_semantics)

    def test_gk_validator_uses_the_shared_graph_key_type(self):
        graph, key = self.make_graph_and_key()
        validator = desb.gk_verification.algorithms.GkValidator()

        self.assertEqual(validator._get_option_type("gk_graph"),
                         (list, desb.gk_verification.Triple))
        self.assertEqual(validator._get_option_type("gk_key"),
                         (desb.gk_verification.GraphKey,))

        validator.load_data(gk_graph=graph, gk_key=key)
        self.assertEqual(validator.get_opts()["gk_key"], key)
        self.assertEqual(validator.get_opts()["gk_graph"], graph)

        validator.execute()

        self.assertFalse(validator.holds)
        self.assertEqual(validator.get_violations(), [("a", "b")])
        self.assertEqual(len(validator.get_violations()), 1)


    def test_gk_does_not_expose_timing_statistics(self):
        for module in (desb.gk_verification, desb.gk_deduplication):
            for name in ("EvaluationStatistics", "ValidationTimingStats",
                         "ChaseStatistics", "DeduplicationTimingStats"):
                self.assertFalse(hasattr(module, name))
        for algorithm in (desb.gk_verification.algorithms.GkValidator(),
                          desb.gk_deduplication.algorithms.GkDeduplicator()):
            self.assertFalse(hasattr(algorithm, "timing_stats"))

    def test_gk_validator_loads_graph_from_csv_path(self):
        _, key = self.make_graph_and_key()
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            path.write_text(
                'subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n'
                '"a,quoted",X,p,entity,"target ""Y""",Y\n'
                'b,X,p,entity,"target ""Y""",Y\n'
            )

            validator = desb.gk_verification.algorithms.GkValidator()
            self.assertEqual(validator._get_option_type("gk_graph_path"), (str,))
            validator.load_data(gk_graph_path=path, gk_key=key)
            self.assertEqual(str(validator.get_opts()["gk_graph_path"]), str(path))
            validator.execute()

            self.assertFalse(validator.holds)
            self.assertEqual(validator.get_violations(), [("a,quoted", "b")])

    def test_gk_reload_resets_execution_options(self):
        graph, key = self.make_graph_and_key()
        validator = desb.gk_verification.algorithms.GkValidator()
        deduplicator = desb.gk_deduplication.algorithms.GkDeduplicator()
        validator.load_data(gk_graph=graph, gk_key=key)
        deduplicator.load_data(gk_graph=graph, gk_keys=[key])
        for algorithm in (validator, deduplicator):
            for _ in range(2):
                algorithm.load_data()
                self.assertEqual(algorithm._get_needed_options(), {"use_localization"})
                algorithm.execute(use_localization=True, use_pairing_filter=True,
                                  use_subgraph_reduction=True)

    def test_gk_compact_standalone_optimizations_own_results_and_share_api(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        ops = gk.optimizations
        self.assertIs(ops, desb.gk_deduplication.optimizations)
        graph = gk.CompactGraph.from_triples(source)
        first = ops.localize(graph, "a", 1)
        second = ops.localize(graph, "b", 1)
        self.assertEqual((first.vertex_count, first.edge_count), (2, 1))
        self.assertEqual({node.id_or_val for node in first.get_vertices()}, {"a", "a_target"})
        pairing = ops.compute_pairing(key, first, second)
        self.assertTrue(pairing.can_pair("a", "b"))
        self.assertFalse(pairing.can_pair("b", "a"))
        self.assertEqual(pairing.pair_count, 2)
        self.assertEqual(pairing.candidate_count(key.root), 1)
        self.assertEqual([(a.id_or_val, b.id_or_val) for a, b in pairing.get_candidates(key.root)],
                         [("a", "b")])
        del graph, first, second
        gc.collect()
        reduced = ops.reduce_subgraphs(pairing)
        del pairing
        gc.collect()
        self.assertEqual([(g.vertex_count, g.edge_count) for g in reduced], [(2, 1), (2, 1)])
        self.assertEqual({node.id_or_val for node in reduced[1].get_vertices()}, {"b", "b_target"})
        validator = gk.algorithms.CompactGkValidator()
        validator.load_data(gk_graph=reduced[0], gk_key=key)
        validator.execute(use_localization=True)
        self.assertTrue(validator.holds)

    def test_gk_compact_standalone_optimizations_handle_empty_and_invalid_inputs(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        ops = gk.optimizations
        graph = gk.CompactGraph.from_triples(source)
        isolated = ops.localize(graph, "a", 0)
        self.assertEqual((isolated.vertex_count, isolated.edge_count), (1, 0))
        pairing = ops.compute_pairing(key, isolated, isolated)
        self.assertEqual(pairing.pair_count, 0)
        self.assertFalse(pairing.can_pair("a", "a"))
        self.assertEqual(pairing.get_candidates(key.root), [])
        self.assertEqual([(g.vertex_count, g.edge_count) for g in ops.reduce_subgraphs(pairing)],
                         [(0, 0), (0, 0)])
        with self.assertRaises(ValueError):
            ops.localize(isolated, "b", 1)
        with self.assertRaises(ValueError):
            ops.localize(graph, "absent", 1)
        with self.assertRaises(TypeError):
            ops.localize(None, "a", 1)
        with self.assertRaises(TypeError):
            ops.compute_pairing(key, None, graph)
        with self.assertRaises(ValueError):
            ops.compute_pairing(key, graph, gk.CompactGraph.from_triples(source))
        with self.assertRaises(ValueError):
            pairing.candidate_count(gk.Variable(gk.VarKind.ENTITY, "unknown"))
        missing = gk.GraphKey([gk.PatternTriple(key.root, "absent", key.pattern[0].object)],
                              key.types, key.root)
        no_matches = ops.compute_pairing(missing, graph, graph)
        self.assertEqual(no_matches.candidate_count(key.root), 0)
        self.assertFalse(no_matches.can_pair("a", "b"))
        self.assertEqual([g.vertex_count for g in ops.reduce_subgraphs(no_matches)], [0, 0])

    def test_gk_compact_standalone_pairing_supports_values_constants_and_wildcards(self):
        gk = desb.gk_verification
        x = gk.Variable(gk.VarKind.ENTITY, "x")
        w = gk.Variable(gk.VarKind.WILDCARD, "w")
        for kind in (gk.VarKind.VALUE, gk.VarKind.CONSTANT):
            value = gk.Variable(kind, "Alice")
            source = []
            for root, company in (("a", "c0"), ("b", "c1")):
                node = gk.Node(gk.NodeKind.ENTITY, root, "Person")
                source.append(gk.Triple(node, "name", gk.Node(gk.NodeKind.VALUE, "Alice")))
                source.append(gk.Triple(node, "worksAt", gk.Node(gk.NodeKind.ENTITY, company, "Company")))
            graph = gk.CompactGraph.from_triples(source)
            key = gk.GraphKey([gk.PatternTriple(x, "name", value), gk.PatternTriple(x, "worksAt", w)],
                              {x: "Person", w: "Company"}, x)
            pairing = gk.optimizations.compute_pairing(key, graph, graph)
            self.assertTrue(pairing.can_pair("a", "b"))
            values = pairing.get_candidates(value)
            self.assertEqual(len(values), 1)
            self.assertEqual(values[0][0].kind, gk.NodeKind.VALUE)
            self.assertEqual(values[0][0].id_or_val, "Alice")
            self.assertEqual(values[0][1].id_or_val, "Alice")

    def test_gk_compact_graph_ownership_csv_and_validator(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        source.append(gk.Triple(gk.Node(gk.NodeKind.ENTITY, "c", "X"),
                                "unrelated", gk.Node(gk.NodeKind.VALUE, "other")))
        graph = gk.CompactGraph.from_triples(iter(source))
        self.assertIs(desb.gk_deduplication.CompactGraph, gk.CompactGraph)
        validator = gk.algorithms.CompactGkValidator()
        self.assertFalse(hasattr(validator, "timing_stats"))
        with self.assertRaises(RuntimeError):
            _ = validator.holds
        validator.load_data(gk_graph=graph, gk_key=key)
        self.assertIs(validator.get_opts()["gk_graph"], graph)
        self.assertEqual(validator._get_option_type("gk_graph"), (gk.CompactGraph,))
        self.assertEqual(graph.edge_count, len(source))
        with self.assertRaises(AttributeError):
            graph.edge_count = 0
        del graph
        gc.collect()
        modes = ({}, {"use_localization": True},
                 {"use_localization": True, "use_pairing_filter": True},
                 {"use_subgraph_reduction": True, "use_pairing_filter": True,
                  "use_localization": True}, {})
        for options in modes:
            validator.execute(**options)
            self.assertFalse(validator.holds)
            self.assertEqual(validator.get_violations(), [("a", "b")])
        with self.assertRaises(ValueError):
            validator.execute(use_localization=False, use_pairing_filter=True)
        with self.assertRaises(ValueError):
            validator.execute(use_localization=True, use_pairing_filter=False,
                              use_subgraph_reduction=True)
        validator.execute(use_localization=True)
        self.assertEqual(validator.get_violations(), [("a", "b")])
        validator.execute()
        self.assertEqual(validator.get_violations(), [("a", "b")])
        with self.assertRaises(ValueError):
            gk.algorithms.CompactGkValidator().load_data(gk_graph=None, gk_key=key)

        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            header = ("subject_id,subject_type,predicate,object_kind,"
                      "object_id_or_value,object_type\n")
            path.write_text(header + "a,X,p,entity,a_target,Y\nb,X,p,entity,b_target,Y\n")
            for options in ({"gk_graph": gk.CompactGraph.from_csv(path)},
                            {"gk_graph_path": path}):
                loaded = gk.algorithms.CompactGkValidator()
                loaded.load_data(gk_key=key, **options)
                for mode in modes:
                    loaded.execute(**mode)
                    self.assertEqual(loaded.get_violations(), [("a", "b")])
            path.write_text(header)
            loaded = gk.algorithms.CompactGkValidator()
            loaded.load_data(gk_graph_path=path, gk_key=key)
            for mode in modes:
                loaded.execute(**mode)
                self.assertTrue(loaded.holds)
                self.assertEqual(loaded.get_violations(), [])
            for subject_type, object_type in (("-", "Y"), ("X", "-")):
                with self.subTest(subject_type=subject_type, object_type=object_type):
                    path.write_text(header + f"a,{subject_type},p,entity,b,{object_type}\n")
                    with self.assertRaises(RuntimeError):
                        gk.CompactGraph.from_csv(path)
                    invalid = [gk.Triple(gk.Node(gk.NodeKind.ENTITY, "a", subject_type),
                                         "p", gk.Node(gk.NodeKind.ENTITY, "b", object_type))]
                    with self.assertRaises(ValueError):
                        gk.CompactGraph.from_triples(invalid)


    def test_gk_compact_options_follow_dependencies(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        validator = gk.algorithms.CompactGkValidator()
        validator.load_data(gk_graph=gk.CompactGraph.from_triples(source), gk_key=key)
        localization = "use_localization"
        pairing = "use_pairing_filter"
        reduction = "use_subgraph_reduction"
        for name in (localization, pairing, reduction):
            self.assertIn(name, validator.get_possible_options())
            self.assertEqual(validator._get_option_type(name), (bool,))
            self.assertTrue(validator.get_description(name))
        self.assertEqual(validator._get_needed_options(), {localization})
        with self.assertRaises(ValueError):
            validator._set_option(pairing, True)
        validator._set_option(localization, True)
        self.assertEqual(validator._get_needed_options(), {pairing})
        validator._set_option(pairing, True)
        self.assertEqual(validator._get_needed_options(), {reduction})
        validator._set_option(reduction, True)
        self.assertEqual(validator._get_needed_options(), set())
        validator._set_option(localization, False)
        self.assertEqual(validator._get_needed_options(), set())
        with self.assertRaises(ValueError):
            validator._set_option(reduction, True)
        validator.execute()
        self.assertEqual(validator.get_violations(), [("a", "b")])
        self.assertEqual(validator._get_needed_options(), {localization})
        # ConfigureAlgo must activate parents before children, regardless of
        # keyword insertion order. False inactive options remain harmless.
        validator.execute(use_subgraph_reduction=True, use_pairing_filter=True,
                          use_localization=True)
        self.assertEqual(validator.get_violations(), [("a", "b")])
        validator.execute(use_subgraph_reduction=False, use_pairing_filter=False,
                          use_localization=False)
        self.assertEqual(validator.get_violations(), [("a", "b")])

    def test_gk_compact_rejects_execution_after_failed_reload(self):
        _, key = self.make_graph_and_key()
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            header = ("subject_id,subject_type,predicate,object_kind,"
                      "object_id_or_value,object_type\n")
            csv = header + "a,X,p,entity,a_target,Y\nb,X,p,entity,b_target,Y\n"
            path.write_text(csv)
            validator = desb.gk_verification.algorithms.CompactGkValidator()
            validator.load_data(gk_graph_path=path, gk_key=key)
            validator.execute()
            self.assertEqual(validator.get_violations(), [("a", "b")])
            path.write_text("invalid CSV\n")
            with self.assertRaises(RuntimeError):
                validator.load_data()
            with self.assertRaises(RuntimeError):
                validator.execute()
            with self.assertRaises(RuntimeError):
                _ = validator.holds
            path.write_text(header)
            validator.load_data()
            validator.execute()
            self.assertTrue(validator.holds)
            path.write_text(csv)
            validator.load_data()
            validator.execute(use_localization=True, use_pairing_filter=True,
                              use_subgraph_reduction=True)
            self.assertEqual(validator.get_violations(), [("a", "b")])

    def test_gk_implementations_share_option_contract(self):
        graph, key = self.make_graph_and_key()
        gk = desb.gk_verification
        plain = gk.algorithms.GkValidator()
        compact = gk.algorithms.CompactGkValidator()
        plain.load_data(gk_graph=graph, gk_key=key)
        compact.load_data(gk_graph=gk.CompactGraph.from_triples(graph), gk_key=key)
        for name in ("use_localization", "use_pairing_filter", "use_subgraph_reduction"):
            self.assertEqual(plain.get_description(name), compact.get_description(name))
            self.assertEqual(plain._get_option_type(name), compact._get_option_type(name))
        for localization, pairing, reduction in ((False, False, False), (True, False, False),
                                                  (True, True, False), (True, True, True),
                                                  (False, False, False)):
            for algorithm in (plain, compact):
                algorithm.execute(use_subgraph_reduction=reduction, use_pairing_filter=pairing,
                                  use_localization=localization)
                self.assertEqual(algorithm._get_needed_options(), {"use_localization"})
            self.assertEqual(plain.get_violations(), compact.get_violations())

    def test_gk_optimizations_preserve_results(self):
        graph, key = self.make_graph_and_key()
        gk = desb.gk_verification
        graph.append(gk.Triple(gk.Node(gk.NodeKind.ENTITY, "c", "X"),
                               "other", gk.Node(gk.NodeKind.VALUE, "unrelated")))
        validator = desb.gk_verification.algorithms.GkValidator()
        validator.load_data(gk_graph=graph, gk_key=key)

        for localization, pairing, reduction in [(False, False, False), (True, False, False),
                                                  (True, True, False), (True, True, True),
                                                  (False, False, False)]:
            with self.subTest(pairing=pairing, reduction=reduction):
                validator.execute(use_localization=localization, use_pairing_filter=pairing,
                                  use_subgraph_reduction=reduction)
                self.assertEqual(validator.get_violations(), [("a", "b")])



    def test_gk_options_follow_config_dependencies(self):
        graph, key = self.make_graph_and_key()
        validator = desb.gk_verification.algorithms.GkValidator()
        deduplicator = desb.gk_deduplication.algorithms.GkDeduplicator()
        validator.load_data(gk_graph=graph, gk_key=key)
        deduplicator.load_data(gk_graph=graph, gk_keys=[key])
        for algorithm in (validator, deduplicator):
            with self.subTest(algorithm=type(algorithm).__name__):
                self.assertEqual(algorithm._get_needed_options(), {"use_localization"})
                for flag in ("use_localization", "use_pairing_filter", "use_subgraph_reduction"):
                    self.assertEqual(algorithm._get_option_type(flag), (bool,))
                with self.assertRaises(ValueError):
                    algorithm.execute(use_pairing_filter=True)
                with self.assertRaises(ValueError):
                    algorithm.execute(use_localization=True, use_subgraph_reduction=True)
                algorithm.execute(use_subgraph_reduction=True, use_pairing_filter=True,
                                  use_localization=True)
                algorithm._set_option("use_localization", True)
                algorithm._set_option("use_pairing_filter", True)
                algorithm._set_option("use_subgraph_reduction", True)
                algorithm._set_option("use_localization", False)
                with self.assertRaises(ValueError):
                    algorithm._set_option("use_subgraph_reduction", True)
                algorithm.execute()
                self.assertEqual(algorithm._get_needed_options(), {"use_localization"})


class TestGkDeduplicationBindings(unittest.TestCase):
    @staticmethod
    def make_graph_and_keys():
        gk = desb.gk_verification
        x = gk.Variable(gk.VarKind.ENTITY, "x")
        y = gk.Variable(gk.VarKind.ENTITY, "y")
        value = gk.Variable(gk.VarKind.VALUE, "value")
        entity_key = gk.GraphKey([gk.PatternTriple(x, "p", y)], {x: "A", y: "Z"}, x)
        value_key = gk.GraphKey([gk.PatternTriple(x, "code", value)], {x: "Z"}, x)

        def entity(identifier, entity_type):
            return gk.Node(gk.NodeKind.ENTITY, identifier, entity_type)

        graph = [
            gk.Triple(entity("a", "A"), "p", entity("c1", "Z")),
            gk.Triple(entity("b", "A"), "p", entity("c2", "Z")),
            gk.Triple(entity("c1", "Z"), "code", gk.Node(gk.NodeKind.VALUE, "shared")),
            gk.Triple(entity("c2", "Z"), "code", gk.Node(gk.NodeKind.VALUE, "shared")),
        ]
        return graph, [entity_key, value_key]

    def test_compact_chase_reaches_fixed_point_with_all_optimizations(self):
        module = desb.gk_deduplication
        self.assertTrue(module.compact_deduplicator_available)
        self.assertIs(module.algorithms.Default, module.algorithms.GkDeduplicator)
        graph, keys = self.make_graph_and_keys()
        algorithm = module.algorithms.CompactGkDeduplicator()
        self.assertEqual(algorithm._get_option_type("gk_graph"), (module.CompactGraph,))
        self.assertEqual(algorithm._get_option_type("gk_keys"), (list, module.GraphKey))
        with self.assertRaises(RuntimeError):
            algorithm.get_clusters()
        algorithm.load_data(gk_graph=module.CompactGraph.from_triples(graph), gk_keys=keys)
        gc.collect()
        for options in ({}, {"use_localization": True},
                        {"use_localization": True, "use_pairing_filter": True},
                        {"use_localization": True, "use_pairing_filter": True,
                         "use_subgraph_reduction": True}, {}):
            algorithm.execute(**options)
            self.assertEqual(algorithm.get_clusters(), [["a", "b"], ["c1", "c2"]])
            self.assertEqual(algorithm.cluster_count, 2)
            self.assertEqual(algorithm.merge_count, 2)
            self.assertEqual(algorithm.get_opts()["gk_graph"].edge_count, len(graph))
            clusters = algorithm.get_clusters()
            clusters[0].clear()
            self.assertEqual(algorithm.get_clusters(), [["a", "b"], ["c1", "c2"]])

    def test_compact_chase_loads_csv_and_rejects_execution_after_failed_reload(self):
        module = desb.gk_deduplication
        _, keys = self.make_graph_and_keys()
        header = ("subject_id,subject_type,predicate,object_kind,"
                  "object_id_or_value,object_type\n")
        csv = header + ("a,A,p,entity,c1,Z\nb,A,p,entity,c2,Z\n"
                        "c1,Z,code,value,shared,-\nc2,Z,code,value,shared,-\n")
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            path.write_text(csv)
            algorithm = module.algorithms.CompactGkDeduplicator()
            algorithm.load_data(gk_graph_path=path, gk_keys=keys)
            algorithm.execute(use_localization=True, use_pairing_filter=True,
                              use_subgraph_reduction=True)
            self.assertEqual(algorithm.get_clusters(), [["a", "b"], ["c1", "c2"]])
            path.write_text("invalid CSV\n")
            with self.assertRaises(RuntimeError):
                algorithm.load_data()
            with self.assertRaises(RuntimeError):
                algorithm.execute()
            with self.assertRaises(RuntimeError):
                algorithm.get_clusters()
            path.write_text(header)
            algorithm.load_data()
            algorithm.execute()
            self.assertEqual(algorithm.get_clusters(), [])
            self.assertEqual(algorithm.merge_count, 0)
            path.write_text(csv)
            algorithm.load_data()
            algorithm.execute()
            self.assertEqual(algorithm.get_clusters(), [["a", "b"], ["c1", "c2"]])

    def test_compact_chase_preserves_singletons_and_checks_every_key(self):
        module = desb.gk_deduplication
        graph, keys = self.make_graph_and_keys()
        key = keys[0]
        absent = module.GraphKey(
            [module.PatternTriple(key.root, "absent", key.pattern[0].object)],
            key.types, key.root,
        )
        for source, input_keys, expected in (
                (graph, [], [["a"], ["b"], ["c1"], ["c2"]]),
                (graph, [absent], [["a"], ["b"], ["c1"], ["c2"]]),
                (graph, [absent, *keys], [["a", "b"], ["c1", "c2"]]),
                ([], keys, [])):
            algorithm = module.algorithms.CompactGkDeduplicator()
            algorithm.load_data(gk_graph=module.CompactGraph.from_triples(source),
                                gk_keys=input_keys)
            algorithm.execute()
            self.assertEqual(algorithm.get_clusters(), expected)
        invalid = module.GraphKey(
            key.pattern, key.types, module.Variable(module.VarKind.ENTITY, "absent"),
        )
        algorithm = module.algorithms.CompactGkDeduplicator()
        with self.assertRaises(ValueError):
            algorithm.load_data(gk_graph=module.CompactGraph.from_triples([]),
                                gk_keys=[absent, invalid])
        with self.assertRaises(RuntimeError):
            algorithm.get_clusters()

    def test_shared_descriptors_clusters_and_repeated_execution(self):
        module = desb.gk_deduplication
        self.assertIs(module.GraphKey, desb.gk_verification.GraphKey)
        graph, keys = self.make_graph_and_keys()
        algorithm = module.algorithms.GkDeduplicator()
        self.assertEqual(algorithm._get_option_type("gk_keys"), (list, module.GraphKey))
        algorithm.load_data(gk_graph=graph, gk_keys=keys)
        self.assertEqual(algorithm.get_opts()["gk_keys"], keys)
        self.assertEqual(algorithm.get_opts()["gk_graph"], graph)
        for _ in range(2):
            algorithm.execute()
            self.assertEqual(algorithm.get_clusters(), [["a", "b"], ["c1", "c2"]])
            self.assertEqual(algorithm.cluster_count, 2)
            self.assertEqual(algorithm.merge_count, 2)
            clusters = algorithm.get_clusters()
            clusters[0].clear()
            self.assertEqual(algorithm.get_clusters(), [["a", "b"], ["c1", "c2"]])

    def test_loads_existing_csv_and_preserves_singletons_without_keys(self):
        _, keys = self.make_graph_and_keys()
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            path.write_text(
                'subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n'
                '"a,quoted",A,p,entity,c1,Z\n'
                'b,A,p,entity,c2,Z\n'
                'c1,Z,code,value,shared,-\n'
                'c2,Z,code,value,shared,-\n'
            )
            for input_keys, expected in [
                (keys, [["a,quoted", "b"], ["c1", "c2"]]),
                ([], [["a,quoted"], ["b"], ["c1"], ["c2"]]),
            ]:
                algorithm = desb.gk_deduplication.algorithms.GkDeduplicator()
                algorithm.load_data(gk_graph_path=path, gk_keys=input_keys)
                algorithm.execute()
                self.assertEqual(algorithm.get_clusters(), expected)
        algorithm = desb.gk_deduplication.algorithms.GkDeduplicator()
        algorithm.load_data(gk_graph=[], gk_keys=[])
        algorithm.execute()
        self.assertEqual(algorithm.get_clusters(), [])
        self.assertEqual(algorithm.merge_count, 0)

    def test_optimizations_preserve_recursive_chase_and_reset_results(self):
        graph, keys = self.make_graph_and_keys()
        algorithm = desb.gk_deduplication.algorithms.GkDeduplicator()
        algorithm.load_data(gk_graph=graph, gk_keys=keys)
        for localization, pairing, reduction in [(False, False, False), (True, False, False),
                                                  (True, True, False), (True, True, True),
                                                  (False, False, False)]:
            with self.subTest(pairing=pairing, reduction=reduction):
                algorithm.execute(use_localization=localization, use_pairing_filter=pairing,
                                  use_subgraph_reduction=reduction)
                self.assertEqual(algorithm.get_clusters(), [["a", "b"], ["c1", "c2"]])
                self.assertEqual(algorithm.merge_count, 2)


class TestMaxFEM(unittest.TestCase):
    # Sequence: event 1 three times, event 2 twice (infrequent at minsup=3),
    # window_size=1 prevents composite episodes.
    # Expected: one maximal episode [[1]] with support 3.
    _SEQUENCE = [[1], [2], [1], [2], [1]]
    _MINSUP = 3
    _WINDOW_SIZE = 1
    _EXPECTED = [([[1]], 3)]

    def _run(self, sequence_arg):
        alg = desb.fem.MaxFEM()
        alg.load_data(sequence=sequence_arg)
        alg.execute(minsup=self._MINSUP, window_size=self._WINDOW_SIZE)
        return alg.get_max_frequent_episodes()

    def test_iterable_input(self):
        result = self._run(self._SEQUENCE)
        self.assertEqual(result, self._EXPECTED)

    def test_path_input(self):
        content = "\n".join(" ".join(str(e) for e in events) for events in self._SEQUENCE)
        with tempfile.NamedTemporaryFile(mode="w", suffix=".txt", delete=False) as f:
            f.write(content)
            tmp_path = pathlib.Path(f.name)
        try:
            result = self._run(tmp_path)
            self.assertEqual(result, self._EXPECTED)
        finally:
            tmp_path.unlink()


if __name__ == "__main__":
    unittest.main()
