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

    def setUp(self):
        triples, self.key = self.make_graph_and_key()
        self.graph = desb.gk_verification.Graph.from_triples(triples)
        self.validator = desb.gk_verification.algorithms.Default()

    def test_graph_and_key_options(self):
        gk = desb.gk_verification
        self.assertIs(gk.algorithms.Default, gk.algorithms.GkValidator)
        self.assertEqual(self.validator._get_option_type("gk_key"), (gk.GraphKey,))
        self.assertEqual(self.validator._get_option_type("gk_graph"), (gk.Graph,))
        self.validator.load_data(gk_graph=self.graph, gk_key=self.key)
        self.assertIs(self.validator.get_opts()["gk_graph"], self.graph)
        self.assertEqual(self.validator.get_opts()["gk_key"], self.key)

    def test_load_rejects_replacing_configured_input(self):
        gk = desb.gk_verification
        other = gk.GraphKey([gk.PatternTriple(self.key.root, "absent", self.key.pattern[0].object)],
                            self.key.types, self.key.root)
        for executed in (False, True):
            validator = gk.algorithms.Default()
            validator.load_data(gk_graph=self.graph, gk_key=self.key)
            if executed:
                validator.execute()
            for replacement in ({"gk_graph": gk.Graph.from_triples([])}, {"gk_key": other},
                                {"gk_graph_path": "unused.csv"}):
                with self.assertRaisesRegex(ValueError, "new algorithm instance"):
                    validator.load_data(**replacement)
            validator.execute()
            self.assertEqual(validator.get_violations(), [("a", "b")])
            validator.load_data()
            self.assertEqual(validator._get_needed_options(), {"use_localization"})
            validator.execute()
            self.assertEqual(validator.get_violations(), [("a", "b")])

    def test_unknown_options_and_partially_configured_inputs(self):
        validator = self.validator
        needed = validator._get_needed_options()
        for invalid in ({"gk_grap": []}, {"use_localization": True}):
            with self.assertRaisesRegex(ValueError, "Unknown GK load_data option"):
                validator.load_data(gk_graph=self.graph, gk_key=self.key, **invalid)
            self.assertEqual(validator._get_needed_options(), needed)
        validator._set_option("gk_graph", self.graph)
        with self.assertRaisesRegex(ValueError, "new algorithm instance"):
            validator.load_data(gk_graph=self.graph, gk_key=self.key)
        validator.load_data(gk_key=self.key)
        for invalid in ({"use_pairing_filte": True}, {"gk_key": self.key},
                        {"threads": 2}, {"unknown": False}):
            with self.assertRaisesRegex(ValueError, "Unknown GK execute option"):
                validator.execute(**invalid)
            validator.execute(use_localization=True, use_pairing_filter=True)
            self.assertFalse(validator.holds)
            self.assertEqual(validator.get_violations(), [("a", "b")])

    def test_failed_initial_load_can_reload_same_source(self):
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            path.write_text("invalid CSV\n")
            with self.assertRaises(RuntimeError):
                self.validator.load_data(gk_graph_path=path, gk_key=self.key)
            with self.assertRaisesRegex(ValueError, "new algorithm instance"):
                self.validator.load_data(gk_graph=self.graph)
            path.write_text("subject_id,subject_type,predicate,object_kind,"
                            "object_id_or_value,object_type\n"
                            "a,X,p,entity,a_target,Y\nb,X,p,entity,b_target,Y\n")
            self.validator.load_data()
            self.validator.execute()
            self.assertEqual(self.validator.get_violations(), [("a", "b")])
            self.assertEqual(self.validator.get_opts()["gk_graph_path"], path)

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

    def test_gk_standalone_optimizations_own_results(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        ops = gk.optimizations
        graph = gk.Graph.from_triples(source)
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
        validator = gk.algorithms.GkValidator()
        validator.load_data(gk_graph=reduced[0], gk_key=key)
        validator.execute(use_localization=True)
        self.assertTrue(validator.holds)

    def test_gk_standalone_optimizations_handle_empty_and_invalid_inputs(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        ops = gk.optimizations
        graph = gk.Graph.from_triples(source)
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
            ops.compute_pairing(key, graph, gk.Graph.from_triples(source))
        with self.assertRaises(ValueError):
            pairing.candidate_count(gk.Variable(gk.VarKind.ENTITY, "unknown"))
        missing = gk.GraphKey([gk.PatternTriple(key.root, "absent", key.pattern[0].object)],
                              key.types, key.root)
        no_matches = ops.compute_pairing(missing, graph, graph)
        self.assertEqual(no_matches.candidate_count(key.root), 0)
        self.assertFalse(no_matches.can_pair("a", "b"))
        self.assertEqual([g.vertex_count for g in ops.reduce_subgraphs(no_matches)], [0, 0])

    def test_gk_standalone_pairing_supports_values_constants_and_wildcards(self):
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
            graph = gk.Graph.from_triples(source)
            key = gk.GraphKey([gk.PatternTriple(x, "name", value), gk.PatternTriple(x, "worksAt", w)],
                              {x: "Person", w: "Company"}, x)
            pairing = gk.optimizations.compute_pairing(key, graph, graph)
            self.assertTrue(pairing.can_pair("a", "b"))
            values = pairing.get_candidates(value)
            self.assertEqual(len(values), 1)
            self.assertEqual(values[0][0].kind, gk.NodeKind.VALUE)
            self.assertEqual(values[0][0].id_or_val, "Alice")
            self.assertEqual(values[0][1].id_or_val, "Alice")

    def test_gk_graph_ownership_csv_and_validator(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        source.append(gk.Triple(gk.Node(gk.NodeKind.ENTITY, "c", "X"),
                                "unrelated", gk.Node(gk.NodeKind.VALUE, "other")))
        graph = gk.Graph.from_triples(iter(source))
        validator = gk.algorithms.GkValidator()
        self.assertFalse(hasattr(validator, "timing_stats"))
        with self.assertRaises(RuntimeError):
            _ = validator.holds
        validator.load_data(gk_graph=graph, gk_key=key)
        self.assertIs(validator.get_opts()["gk_graph"], graph)
        self.assertEqual(validator._get_option_type("gk_graph"), (gk.Graph,))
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
            gk.algorithms.GkValidator().load_data(gk_graph=None, gk_key=key)

        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            header = ("subject_id,subject_type,predicate,object_kind,"
                      "object_id_or_value,object_type\n")
            path.write_text(header + "a,X,p,entity,a_target,Y\nb,X,p,entity,b_target,Y\n")
            for options in ({"gk_graph": gk.Graph.from_csv(path)},
                            {"gk_graph_path": path}):
                loaded = gk.algorithms.GkValidator()
                loaded.load_data(gk_key=key, **options)
                for mode in modes:
                    loaded.execute(**mode)
                    self.assertEqual(loaded.get_violations(), [("a", "b")])
            path.write_text(header)
            loaded = gk.algorithms.GkValidator()
            loaded.load_data(gk_graph_path=path, gk_key=key)
            for mode in modes:
                loaded.execute(**mode)
                self.assertTrue(loaded.holds)
                self.assertEqual(loaded.get_violations(), [])
            for subject_type, object_type in (("-", "Y"), ("X", "-")):
                with self.subTest(subject_type=subject_type, object_type=object_type):
                    path.write_text(header + f"a,{subject_type},p,entity,b,{object_type}\n")
                    with self.assertRaises(RuntimeError):
                        gk.Graph.from_csv(path)
                    invalid = [gk.Triple(gk.Node(gk.NodeKind.ENTITY, "a", subject_type),
                                         "p", gk.Node(gk.NodeKind.ENTITY, "b", object_type))]
                    with self.assertRaises(ValueError):
                        gk.Graph.from_triples(invalid)

    def test_gk_options_follow_dependencies(self):
        source, key = self.make_graph_and_key()
        gk = desb.gk_verification
        validator = gk.algorithms.GkValidator()
        validator.load_data(gk_graph=gk.Graph.from_triples(source), gk_key=key)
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

    def test_gk_rejects_execution_after_failed_reload(self):
        _, key = self.make_graph_and_key()
        with tempfile.TemporaryDirectory() as directory:
            path = pathlib.Path(directory) / "graph.csv"
            header = ("subject_id,subject_type,predicate,object_kind,"
                      "object_id_or_value,object_type\n")
            csv = header + "a,X,p,entity,a_target,Y\nb,X,p,entity,b_target,Y\n"
            path.write_text(csv)
            validator = desb.gk_verification.algorithms.GkValidator()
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
