export interface Challenge {
  username: string;
  rank: number;
  score: number;
}

export interface Opponent {
  username: string;
  rank: number;
  score: number;
}

export interface MatchState {
  matchId: string;
  color: 'white' | 'black';
  opponent: string;
  fen: string;
  turnColor: 'white' | 'black';
  dests: Record<string, string[]>;
  lastMove?: [string, string];
  check?: 'white' | 'black' | '';
  result?: 'ongoing' | 'checkmate' | 'stalemate' | 'draw';
}