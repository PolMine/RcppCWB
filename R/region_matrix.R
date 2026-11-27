#' Get Matrix with Regions for Strucs.
#' 
#' The return value is an `integer` matrix with the left and right corpus
#' positions of the strucs in columns one and two, respectively. For negative
#' struc values in the input vector, the matrix reports `NA` values.
#' 
#' @param corpus A CWB corpus (length-one `character` vector).
#' @param s_attribute A structural attribute (length-one `character` vector).
#' @param strucs Integer vector with strucs.
#' @param registry Registry directory with registry file.
#' @rdname get_region_matrix
#' @export get_region_matrix
#' @return A matrix with integer values indicating left and right corpus
#'   positions (columns 1 and 2, respectively).
#' @examples 
#' y <- get_region_matrix(
#'   corpus = "REUTERS",
#'   s_attribute = "id",
#'   strucs = 0L:5L,
#'   registry = get_tmp_registry()
#' )
get_region_matrix <- function(corpus, s_attribute, strucs, registry = Sys.getenv("CORPUS_REGISTRY")){
  check_registry(registry)
  check_corpus(corpus, registry)
  check_strucs(corpus = corpus, s_attribute = s_attribute, strucs = strucs, registry = registry)
  .get_region_matrix(corpus = corpus, s_attribute = s_attribute, strucs = strucs, registry = registry)
}


#' Get IDs and Counts for Region Matrices.
#' 
#' @param corpus a CWB corpus
#' @param p_attribute a positional attribute
#' @param registry registry directory
#' @param matrix a regions matrix
#' @rdname region_matrix_ops
#' @name region_matrix_ops
#' @export region_matrix_to_ids
#' @examples
#' # Scenario 1: Get full text for a subcorpus defined by regions
#' m <- get_region_matrix(
#'   corpus = "REUTERS", s_attribute = "places",
#'   strucs = 4L:5L, registry = get_tmp_registry()
#'   )
#' ids <- region_matrix_to_ids(
#'   corpus = "REUTERS", p_attribute = "word",
#'   registry = get_tmp_registry(), matrix = m
#'   )
#' tokenstream <- cl_id2str(
#'   corpus = "REUTERS", p_attribute = "word",
#'   registry = get_tmp_registry(), id = ids
#'   )
#' txt <- paste(tokenstream, collapse = " ")
#' txt
#' 
#' # Scenario 2: Get data.frame with counts for region matrix
#' y <- region_matrix_to_count_matrix(
#'   corpus = "REUTERS", p_attribute = "word",
#'   registry = get_tmp_registry(), matrix = m
#'   )
#' df <- as.data.frame(y)
#' colnames(df) <- c("token_id", "count")
#' df[["token"]] <- cl_id2str(
#'   "REUTERS", p_attribute = "word",
#'   registry = get_tmp_registry(), id = df[["token_id"]]
#'   )
#' df[order(df[["count"]], decreasing = TRUE),]
#' head(df)
region_matrix_to_ids <- function(corpus, p_attribute, registry = Sys.getenv("CORPUS_REGISTRY"), matrix){
  check_registry(registry)
  check_corpus(corpus, registry)
  check_p_attribute(p_attribute = p_attribute, corpus = corpus, registry = registry)
  check_region_matrix(region_matrix = matrix)
  .region_matrix_to_ids(corpus = corpus, p_attribute = p_attribute, registry = registry, matrix = matrix)
}


#' @rdname region_matrix_ops
#' @export region_matrix_to_count_matrix
region_matrix_to_count_matrix <- function(corpus, p_attribute, registry = Sys.getenv("CORPUS_REGISTRY"), matrix){
  check_registry(registry)
  check_corpus(corpus, registry)
  check_p_attribute(p_attribute = p_attribute, corpus = corpus, registry = registry)
  stopifnot(is.matrix(matrix))
  .region_matrix_to_count_matrix(corpus = corpus, p_attribute = p_attribute, registry = registry, matrix = matrix)
}

#' @rdname region_matrix_ops
#' @param s_attribute If not `NULL`, a structural attribute (length-one
#'   `character` vector), typically indicating a sentence ("s").
#' @param boundary Structural attribute (length-one `character` vector) that
#'   serves as a boundary and that shall not be transgressed.
#' @param left An `integer` value, number of strucs to move to the left.
#' @param right An `integer` value, number of strucs to move to the right.
#' @export
region_matrix_context <- function(corpus, registry = Sys.getenv("CORPUS_REGISTRY"), matrix, p_attribute, s_attribute, boundary, left, right){
  
  if (!is.null(s_attribute)){
    check_s_attribute(s_attribute = s_attribute, corpus = corpus, registry = registry)
  }
  
  if (!is.null(boundary)){
    check_s_attribute(s_attribute = boundary, corpus = corpus, registry = registry)
  }

  .region_matrix_context(
    corpus = corpus,
    registry = registry,
    region_matrix = matrix,
    p_attribute = p_attribute,
    s_attribute = s_attribute,
    boundary = boundary,
    left = as.integer(left),
    right = as.integer(right)
  )
}

#' @details `ranges_to_cpos()` will turn a `matrix` of ranges into an `integer` 
#'   vector with the individual corpus positions covered by the ranges.
#' @rdname region_matrix_ops
#' @param ranges A two-column integer `matrix` of ranges (left and right corpus
#'   positions in first and second column, respectively).
#' @export
ranges_to_cpos <- function(ranges){
  stopifnot(is.integer(ranges), is.matrix(ranges))
  
  if (any(is.na(ranges))){
    drop <- unique(c(which(is.na(ranges[,1])), which(is.na(ranges[,2]))))
    warning(
      sprintf("matrix includes NA values, dropping %d rows", length(drop))
    )
    ranges <- ranges[-drop,]
    # if only one row left, we have a vector to be turned into matrix again
    if (length(ranges) == 2L) ranges <- matrix(ranges, nrow = 1L)
  }
  
  if (nrow(ranges) == 0L) return(integer())
  
  stopifnot(all(ranges[,2] >= ranges[,1]))
  
  if (ncol(ranges) != 2L){
    warning(
      "ranges_to_cpos() requires two-column integer matrix as input ",
      sprintf("but input matrix has %d columns!", ncol(ranges))
    )
  }
  .ranges_to_cpos(ranges)
}

#' Write Regions to JSON Lines File.
#'
#' Decode the regions of a region matrix and write them to a JSON Lines
#' (JSONL) file, one JSON object per region and line. Writing happens in
#' compiled code while iterating over regions, so that large corpora can be
#' exported without building the full text in memory. The output is intended
#' as input for downstream tools such as tokenizers and language models (e.g.
#' for computing embeddings).
#'
#' Each line is a JSON object with the following fields: `id` (as provided by
#' argument `id`), `cpos_left` and `cpos_right` (corpus positions of the
#' region), one field for each structural attribute in `s_attributes`, and
#' `text` (the decoded tokens of positional attribute `p_attribute`, joined by
#' `collapse`).
#'
#' Values of structural attributes are looked up at the left corpus position
#' of a region. If the structural attribute has no values, the struc number is
#' written. If the position is not covered by a region of the structural
#' attribute, the value is `null`.
#'
#' Output is always UTF-8. Corpora with charset "utf8" are written as is,
#' corpora with charset "latin1" are converted to UTF-8. Other charsets are not
#' supported.
#'
#' @param corpus ID of a CWB corpus (length-one `character` vector).
#' @param p_attribute Positional attribute to decode (length-one `character`
#'   vector).
#' @param registry Registry directory.
#' @param matrix A two-column `integer` matrix with regions, left corpus
#'   positions in column 1, right corpus positions in column 2.
#' @param file Path of the output file.
#' @param s_attributes A `character` vector with structural attributes the
#'   values of which shall be included as fields. Names may not be "id",
#'   "cpos_left", "cpos_right" or "text".
#' @param id An `integer` or `character` vector with identifiers of the
#'   regions, with length identical to the number of rows of `matrix`.
#'   Defaults to the left corpus positions of the regions.
#' @param collapse A length-one `character` vector, the separator inserted
#'   between tokens.
#' @param append A `logical` value, whether to append to `file` rather than to
#'   overwrite it.
#' @return The number of lines written (an `integer` value), invisibly.
#' @export region_matrix_to_jsonl
#' @rdname region_matrix_to_jsonl
#' @examples
#' m <- get_region_matrix(
#'   corpus = "REUTERS", s_attribute = "id",
#'   strucs = 0L:19L, registry = get_tmp_registry()
#' )
#' fname <- tempfile(fileext = ".jsonl")
#' region_matrix_to_jsonl(
#'   corpus = "REUTERS", p_attribute = "word",
#'   registry = get_tmp_registry(), matrix = m,
#'   s_attributes = "places",
#'   id = cl_struc2str(
#'     corpus = "REUTERS", s_attribute = "id",
#'     struc = 0L:19L, registry = get_tmp_registry()
#'   ),
#'   file = fname
#' )
#' readLines(fname, n = 1L)
region_matrix_to_jsonl <- function(corpus, p_attribute, registry = Sys.getenv("CORPUS_REGISTRY"), matrix, file, s_attributes = character(), id = matrix[,1], collapse = " ", append = FALSE){
  check_registry(registry)
  check_corpus(corpus, registry)
  check_p_attribute(p_attribute = p_attribute, corpus = corpus, registry = registry)
  for (s_attr in s_attributes)
    check_s_attribute(s_attribute = s_attr, corpus = corpus, registry = registry)

  reserved <- c("id", "cpos_left", "cpos_right", "text")
  if (any(s_attributes %in% reserved))
    stop("names of s_attributes may not be one of: ", paste(reserved, collapse = ", "))
  if (any(duplicated(s_attributes))) stop("s_attributes may not include duplicates")

  if (!is.matrix(matrix) || ncol(matrix) != 2L) stop("matrix needs to be a two-column matrix")
  if (!is.integer(matrix)) storage.mode(matrix) <- "integer"
  if (anyNA(matrix)) stop("matrix may not include NA values")
  check_region_matrix(region_matrix = matrix)

  if (is.numeric(id) && !is.integer(id)) id <- as.integer(id)
  if (is.factor(id)) id <- as.character(id)
  if (!is.integer(id) && !is.character(id)) stop("id needs to be an integer or character vector")
  if (length(id) != nrow(matrix)) stop("length of id needs to be identical with number of rows of matrix")
  if (is.character(id)) id <- enc2utf8(id)

  if (!is.character(collapse) || length(collapse) != 1L) stop("collapse needs to be a length-one character vector")
  collapse <- enc2utf8(collapse)
  if (!is.character(file) || length(file) != 1L) stop("file needs to be a length-one character vector")
  if (!is.logical(append) || length(append) != 1L || is.na(append)) stop("append needs to be TRUE or FALSE")

  charset <- cl_charset_name(corpus = corpus, registry = registry)
  if (!charset %in% c("utf8", "latin1"))
    stop(sprintf("charset of corpus is '%s', only 'utf8' and 'latin1' are supported", charset))

  n <- .region_matrix_to_jsonl(
    corpus = corpus, p_attribute = p_attribute, registry = registry,
    matrix = matrix, id = id, s_attributes = s_attributes,
    filename = path.expand(file), latin1 = charset == "latin1",
    append = append, collapse = collapse
  )
  invisible(n)
}
