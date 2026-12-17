import { CHESS_SIDE, ChessPiece, ChessSide, FILES, RANKS, Square } from "./constants";

export function isValidSquare(value: string): value is Square {
  return (
    value.length === 2 &&
    (FILES as readonly string[]).includes(value[0]) &&
    (RANKS as readonly string[]).includes(value[1])
  );
}

export function getPieceSide(piece: ChessPiece): ChessSide {
  return piece < 'a'
    ? CHESS_SIDE.WHITE
    : CHESS_SIDE.BLACK;
}