library(RcppCWB)

testthat::context("region_matrix_to_jsonl")

test_that(
  "region_matrix_to_jsonl() writes valid JSONL matching decoded text (latin1 corpus)",
  {
    registry <- get_tmp_registry()
    strucs <- 0L:19L
    m <- get_region_matrix(
      corpus = "REUTERS", s_attribute = "id", strucs = strucs, registry = registry
    )
    ids <- cl_struc2str(corpus = "REUTERS", s_attribute = "id", struc = strucs, registry = registry)
    fname <- tempfile(fileext = ".jsonl")
    n <- region_matrix_to_jsonl(
      corpus = "REUTERS", p_attribute = "word", registry = registry,
      matrix = m, s_attributes = c("places", "topics_cat"), id = ids, file = fname
    )
    expect_identical(n, nrow(m))

    lines <- readLines(fname, encoding = "UTF-8")
    expect_identical(length(lines), nrow(m))
    expect_true(all(vapply(lines, jsonlite::validate, logical(1))))

    y <- jsonlite::stream_in(file(fname, encoding = "UTF-8"), verbose = FALSE)
    expect_identical(y[["id"]], ids)
    expect_identical(y[["cpos_left"]], m[,1])
    expect_identical(y[["cpos_right"]], m[,2])

    places <- cl_struc2str(corpus = "REUTERS", s_attribute = "places", struc = strucs, registry = registry)
    expect_identical(y[["places"]], iconv(places, from = "latin1", to = "UTF-8"))

    txt <- apply(m, 1, function(r){
      tokens <- cl_cpos2str(
        corpus = "REUTERS", p_attribute = "word",
        cpos = r[1]:r[2], registry = registry
      )
      paste(iconv(tokens, from = "latin1", to = "UTF-8"), collapse = " ")
    })
    expect_identical(y[["text"]], txt)
  }
)

test_that(
  "region_matrix_to_jsonl() for utf8 corpus, default id, collapse, append",
  {
    registry <- get_tmp_registry()
    m <- matrix(c(0L, 9L, 10L, 19L), ncol = 2L, byrow = TRUE)
    fname <- tempfile(fileext = ".jsonl")
    region_matrix_to_jsonl(
      corpus = "UNGA", p_attribute = "word", registry = registry,
      matrix = m, file = fname, collapse = "|"
    )
    region_matrix_to_jsonl(
      corpus = "UNGA", p_attribute = "word", registry = registry,
      matrix = m[1,,drop = FALSE], file = fname, append = TRUE
    )
    y <- jsonlite::stream_in(file(fname, encoding = "UTF-8"), verbose = FALSE)
    expect_identical(nrow(y), 3L)
    expect_identical(y[["id"]], c(0L, 10L, 0L))
    tokens <- cl_cpos2str(corpus = "UNGA", p_attribute = "word", cpos = 0:9, registry = registry)
    expect_identical(y[["text"]][1], paste(tokens, collapse = "|"))
    expect_identical(y[["text"]][3], paste(tokens, collapse = " "))
  }
)

test_that(
  "region_matrix_to_jsonl() rejects invalid input",
  {
    registry <- get_tmp_registry()
    m <- matrix(c(0L, 9L), ncol = 2L)
    fname <- tempfile(fileext = ".jsonl")
    expect_error(region_matrix_to_jsonl(
      corpus = "REUTERS", p_attribute = "word", registry = registry,
      matrix = m, file = fname, s_attributes = "id"
    ))
    expect_error(region_matrix_to_jsonl(
      corpus = "REUTERS", p_attribute = "word", registry = registry,
      matrix = m, file = fname, id = 1:2
    ))
    expect_error(region_matrix_to_jsonl(
      corpus = "REUTERS", p_attribute = "word", registry = registry,
      matrix = matrix(c(9L, 0L), ncol = 2L), file = fname
    ))
    expect_error(region_matrix_to_jsonl(
      corpus = "REUTERS", p_attribute = "foo", registry = registry,
      matrix = m, file = fname
    ))
  }
)


test_that(
  "region_matrix_to_jsonl() converts latin1 to UTF-8 and escapes JSON",
  {
    regdir <- get_tmp_registry()
    vrt_dir <- file.path(tempdir(), "jsonl_latin1_vrt")
    data_dir <- file.path(tempdir(), "jsonl_latin1_data")
    dir.create(vrt_dir, showWarnings = FALSE)
    dir.create(data_dir, showWarnings = FALSE)

    tokens <- c("Herr", "Präsident", "!", "\"", "Straße", "back\\slash", "\"")
    vrt <- c('<p speaker="Müller">', tokens, "</p>")
    writeBin(
      iconv(paste0(paste(vrt, collapse = "\n"), "\n"), from = "UTF-8", to = "latin1", toRaw = TRUE)[[1]],
      file.path(vrt_dir, "doc.vrt")
    )

    cwb_encode(
      corpus = "JSONLTEST", registry = regdir, vrt_dir = vrt_dir,
      data_dir = data_dir, encoding = "latin1", p_attributes = "word",
      s_attributes = list(p = "speaker")
    )
    cwb_makeall(corpus = "JSONLTEST", p_attribute = "word", registry = regdir)
    expect_identical(cl_charset_name(corpus = "JSONLTEST", registry = regdir), "latin1")

    fname <- tempfile(fileext = ".jsonl")
    region_matrix_to_jsonl(
      corpus = "JSONLTEST", p_attribute = "word", registry = regdir,
      matrix = matrix(c(0L, length(tokens) - 1L), ncol = 2L),
      s_attributes = "p_speaker", file = fname
    )
    line <- readLines(fname, encoding = "UTF-8")
    expect_true(jsonlite::validate(line))
    expect_true(validUTF8(line))
    y <- jsonlite::fromJSON(line)
    expect_identical(y[["text"]], paste(tokens, collapse = " "))
    expect_identical(y[["p_speaker"]], "Müller")
  }
)
