export const CHESS_SIDE = {
  WHITE: 'w',
  BLACK: 'b',
} as const;

export type ChessSide = (typeof CHESS_SIDE)[keyof typeof CHESS_SIDE];

export const CHESS_PIECES = {
  WHITE_KING: 'K',
  WHITE_QUEEN: 'Q',
  WHITE_ROOK: 'R',
  WHITE_BISHOP: 'B',
  WHITE_KNIGHT: 'N',
  WHITE_PAWN: 'P',
  BLACK_KING: 'k',
  BLACK_QUEEN: 'q',
  BLACK_ROOK: 'r',
  BLACK_BISHOP: 'b',
  BLACK_KNIGHT: 'n',
  BLACK_PAWN: 'p',
} as const;

export type ChessPiece = (typeof CHESS_PIECES)[keyof typeof CHESS_PIECES];

export const PIECE_SYMBOLS: Record<ChessPiece, string> = {
  [CHESS_PIECES.WHITE_KING]: '♔',
  [CHESS_PIECES.WHITE_QUEEN]: '♕',
  [CHESS_PIECES.WHITE_ROOK]: '♖',
  [CHESS_PIECES.WHITE_BISHOP]: '♗',
  [CHESS_PIECES.WHITE_KNIGHT]: '♘',
  [CHESS_PIECES.WHITE_PAWN]: '♙',
  [CHESS_PIECES.BLACK_KING]: '♚',
  [CHESS_PIECES.BLACK_QUEEN]: '♛',
  [CHESS_PIECES.BLACK_ROOK]: '♜',
  [CHESS_PIECES.BLACK_BISHOP]: '♝',
  [CHESS_PIECES.BLACK_KNIGHT]: '♞',
  [CHESS_PIECES.BLACK_PAWN]: '♟',
};

export const FILES = ['a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'] as const;
export const RANKS = ['8', '7', '6', '5', '4', '3', '2', '1'] as const;

export type ChessFile = (typeof FILES)[number];
export type ChessRank = (typeof RANKS)[number];
export type Square = `${ChessFile}${ChessRank}`;

export type BoardState = Partial<Record<Square, ChessPiece>>;

export const INITIAL_BOARD: BoardState = {
  a8: CHESS_PIECES.BLACK_ROOK,
  b8: CHESS_PIECES.BLACK_KNIGHT,
  c8: CHESS_PIECES.BLACK_BISHOP,
  d8: CHESS_PIECES.BLACK_QUEEN,
  e8: CHESS_PIECES.BLACK_KING,
  f8: CHESS_PIECES.BLACK_BISHOP,
  g8: CHESS_PIECES.BLACK_KNIGHT,
  h8: CHESS_PIECES.BLACK_ROOK,
  a7: CHESS_PIECES.BLACK_PAWN,
  b7: CHESS_PIECES.BLACK_PAWN,
  c7: CHESS_PIECES.BLACK_PAWN,
  d7: CHESS_PIECES.BLACK_PAWN,
  e7: CHESS_PIECES.BLACK_PAWN,
  f7: CHESS_PIECES.BLACK_PAWN,
  g7: CHESS_PIECES.BLACK_PAWN,
  h7: CHESS_PIECES.BLACK_PAWN,
  a2: CHESS_PIECES.WHITE_PAWN,
  b2: CHESS_PIECES.WHITE_PAWN,
  c2: CHESS_PIECES.WHITE_PAWN,
  d2: CHESS_PIECES.WHITE_PAWN,
  e2: CHESS_PIECES.WHITE_PAWN,
  f2: CHESS_PIECES.WHITE_PAWN,
  g2: CHESS_PIECES.WHITE_PAWN,
  h2: CHESS_PIECES.WHITE_PAWN,
  a1: CHESS_PIECES.WHITE_ROOK,
  b1: CHESS_PIECES.WHITE_KNIGHT,
  c1: CHESS_PIECES.WHITE_BISHOP,
  d1: CHESS_PIECES.WHITE_QUEEN,
  e1: CHESS_PIECES.WHITE_KING,
  f1: CHESS_PIECES.WHITE_BISHOP,
  g1: CHESS_PIECES.WHITE_KNIGHT,
  h1: CHESS_PIECES.WHITE_ROOK,
};

export interface Opponent {
  username: string;
  rank: number;
  score: number;
}

export interface Challenge {
  username: string;
  rank?: number;
  score?: number;
}

export interface ActiveMatch {
  whiteUser: string;
  blackUser: string;
  myColor: ChessSide;
}

export interface MatchResult {
  whiteUser: string;
  blackUser: string;
  result: string;
  reason: string;
  score: string;
  matchFile: string;
}