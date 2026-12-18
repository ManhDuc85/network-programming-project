'use client';

import { useEffect, useState } from 'react';
import {
  ActiveMatch,
  BoardState,
  CHESS_PIECES,
  CHESS_SIDE,
  ChessSide,
  FILES,
  INITIAL_BOARD,
  MatchResult,
  PIECE_SYMBOLS,
  RANKS,
  Square,
} from '@shared/types/constants';
import {
    getPieceSide,
    isValidSquare,
} from '@shared/types/ultility';
import styles from './page.module.scss';

interface ChessBoardProps {
  boardLocked: boolean;
  match: ActiveMatch;
  currentUser: string;
  opponentMove: { from: string; to: string } | null;
  myMove: { from: string; to: string } | null;
  matchResult: MatchResult | null;
  onSendMove: (from: Square, to: Square) => Promise<void>;
  onResign: () => Promise<void>;
  onExitMatch: () => void;
}

export default function ChessBoard({
  boardLocked,
  match,
  currentUser,
  opponentMove,
  myMove,
  matchResult,
  onSendMove,
  onResign,
  onExitMatch,
}: ChessBoardProps) {
  const [board, setBoard] = useState<BoardState>(INITIAL_BOARD);
  const [turn, setTurn] = useState<ChessSide>(CHESS_SIDE.WHITE);
  const [selectedSquare, setSelectedSquare] = useState<Square | null>(null);
  const [moveToSquare, setMoveToSquare] = useState<Square | null>(null);
  const [lastMove, setLastMove] = useState<{ from: Square; to: Square } | null>(null);
  const [isSubmitting, setIsSubmitting] = useState(false);

  const isWhite = match.myColor === CHESS_SIDE.WHITE;
  const isMyTurn = turn === match.myColor && !matchResult;
  const opponentName = isWhite ? match.blackUser : match.whiteUser;

  const displayRanks = isWhite ? RANKS : [...RANKS].reverse();
  const displayFiles = isWhite ? FILES : [...FILES].reverse();

  const applyMoveToBoard = (
    prev: BoardState,
    from: Square,
    to: Square
  ): BoardState => {
    const next: BoardState = { ...prev };
    const piece = next[from];
    if (!piece) return prev;

    delete next[from];

    // Auto-promote pawn to Queen on 8th/1st rank
    if (piece === CHESS_PIECES.WHITE_PAWN && to.endsWith('8')) {
      next[to] = CHESS_PIECES.WHITE_QUEEN;
    } else if (piece === CHESS_PIECES.BLACK_PAWN && to.endsWith('1')) {
      next[to] = CHESS_PIECES.BLACK_QUEEN;
    } else {
      next[to] = piece;
    }

    // Castling rook movement
    if (
      piece === CHESS_PIECES.WHITE_KING &&
      from === 'e1' &&
      to === 'g1' &&
      next.h1 === CHESS_PIECES.WHITE_ROOK
    ) {
      next.f1 = CHESS_PIECES.WHITE_ROOK;
      delete next.h1;
    } else if (
      piece === CHESS_PIECES.WHITE_KING &&
      from === 'e1' &&
      to === 'c1' &&
      next.a1 === CHESS_PIECES.WHITE_ROOK
    ) {
      next.d1 = CHESS_PIECES.WHITE_ROOK;
      delete next.a1;
    } else if (
      piece === CHESS_PIECES.BLACK_KING &&
      from === 'e8' &&
      to === 'g8' &&
      next.h8 === CHESS_PIECES.BLACK_ROOK
    ) {
      next.f8 = CHESS_PIECES.BLACK_ROOK;
      delete next.h8;
    } else if (
      piece === CHESS_PIECES.BLACK_KING &&
      from === 'e8' &&
      to === 'c8' &&
      next.a8 === CHESS_PIECES.BLACK_ROOK
    ) {
      next.d8 = CHESS_PIECES.BLACK_ROOK;
      delete next.a8;
    }

    return next;
  };

  // Apply incoming Server Push <from> <to>
  useEffect(() => {
    if (!opponentMove) return;
    if (!isValidSquare(opponentMove.from) || !isValidSquare(opponentMove.to)) return;

    const { from, to } = opponentMove;
    setBoard((prev) => applyMoveToBoard(prev, from, to));
    setLastMove({ from, to });
    setTurn(match.myColor);
    setSelectedSquare(null);
    setMoveToSquare(null);
  }, [opponentMove, match.myColor]);

  useEffect(() => {
    if (!myMove) return;
    if (!isValidSquare(myMove.from) || !isValidSquare(myMove.to)) return;

    const { from, to } = myMove;
    setBoard((prev) => applyMoveToBoard(prev, from, to));
    setLastMove({ from, to });
    setTurn(match.myColor === CHESS_SIDE.WHITE ? CHESS_SIDE.BLACK : CHESS_SIDE.WHITE);
    setSelectedSquare(null);
    setMoveToSquare(null);
  }, [myMove, match.myColor]);

  const handleSquareClick = async (square: Square) => {
    if (!isMyTurn || isSubmitting || boardLocked) return;

    const clickedPiece = board[square];

    // Toggle selected chess piece
    if (clickedPiece && getPieceSide(clickedPiece) === match.myColor) {
      setSelectedSquare(selectedSquare === square ? null : square);
      return;
    }
    setMoveToSquare(square);

    // Attempt move from selectedSquare -> clicked square
    if (selectedSquare) {
      setIsSubmitting(true);
      await onSendMove(selectedSquare, square);
      setIsSubmitting(false);
    }
  };

  return (
    <div className={styles.matchContainer}>
      {/* Top Player Bar (Opponent) */}
      <div className={styles.playerBar}>
        <div className={styles.playerInfo}>
          <span
            className={`${styles.colorDot} ${
              isWhite ? styles.blackDot : styles.whiteDot
            }`}
          />
          <span className={styles.playerName}>{opponentName}</span>
        </div>
        {!isMyTurn && !matchResult && (
          <span className={styles.turnBadge}>Opponent's Turn</span>
        )}
      </div>

      {/* 8x8 Chess Grid */}
      <div className={styles.boardWrapper}>
        <div className={styles.boardGrid}>
          {displayRanks.map((rank, rIdx) =>
            displayFiles.map((file, fIdx) => {
              const square: Square = `${file}${rank}` as Square;
              const piece = board[square];
              const isLight = (FILES.indexOf(file) + RANKS.indexOf(rank)) % 2 === 0;
              const isSelected = selectedSquare === square;
              const isMoveTo = moveToSquare === square;
              const isLast =
                lastMove?.from === square || lastMove?.to === square;

              return (
                <button
                  key={square}
                  type="button"
                  onClick={() => handleSquareClick(square)}
                  className={`${styles.square} ${
                    isLight ? styles.lightSquare : styles.darkSquare
                  } ${isSelected ? styles.selectedSquare : ''} ${
                    isMoveTo ? styles.moveToSquare : ''
                  } ${isLast ? styles.lastMoveSquare : ''}`}
                >
                  {fIdx === 0 && (
                    <span className={styles.rankLabel}>{rank}</span>
                  )}
                  {rIdx === 7 && (
                    <span className={styles.fileLabel}>{file}</span>
                  )}
                  {piece && (
                    <span
                      className={`${styles.piece} ${
                        getPieceSide(piece) === CHESS_SIDE.WHITE
                          ? styles.whitePiece
                          : styles.blackPiece
                      }`}
                    >
                      {PIECE_SYMBOLS[piece]}
                    </span>
                  )}
                </button>
              );
            })
          )}
        </div>
      </div>

      {/* Bottom Player Bar (You) + Resign */}
      <div className={styles.playerBar}>
        <div className={styles.playerInfo}>
          <span
            className={`${styles.colorDot} ${
              isWhite ? styles.whiteDot : styles.blackDot
            }`}
          />
          <span className={styles.playerName}>{currentUser} (You)</span>
        </div>

        <div className={styles.controls}>
          {isMyTurn && <span className={styles.yourTurnBadge}>Your Turn</span>}
          {!matchResult && (
            <button
              type="button"
              className={styles.resignBtn}
              onClick={onResign}
            >
              Resign
            </button>
          )}
        </div>
      </div>

      {/* Match Result Overlay */}
      {matchResult && (
        <div className={styles.resultOverlay}>
          <div className={styles.resultCard}>
            <h3 className={styles.resultTitle}>Match Ended</h3>
            <p className={styles.resultDetail}>
              Result: <strong>{matchResult.result}</strong> ({matchResult.reason})
            </p>
            <p className={styles.resultDetail}>
              Updated Score: <strong>{matchResult.score}</strong>
            </p>
            <button
              type="button"
              className={styles.lobbyBtn}
              onClick={onExitMatch}
            >
              Back to Lobby
            </button>
          </div>
        </div>
      )}
    </div>
  );
}